
#include "slipstream/server/network_thread.hpp"

#include <poll.h>
#include <stdio.h>
#include <sys/socket.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <optional>
#include <span>
#include <stop_token>
#include <utility>
#include <variant>

#include "slipstream/codec/encoder.hpp"
#include "slipstream/codec/frame_accumulator.hpp"
#include "slipstream/codec/frame_header.hpp"
#include "slipstream/codec/msg_traits.hpp"
#include "slipstream/concurrency/spsc_queue.hpp"
#include "slipstream/messages/gcmd.hpp"
#include "slipstream/messages/gcoe.hpp"
#include "slipstream/messages/messages.hpp"
#include "slipstream/net/listener.hpp"
#include "slipstream/net/tcp_connection.hpp"
#include "slipstream/net/tcp_error_result.hpp"
#include "slipstream/server/line_buffer.hpp"
#include "slipstream/server/market_event.hpp"
#include "slipstream/server/scope_exit.hpp"
#include "slipstream/server/session_state.hpp"
#include "slipstream/server/thread_channels.hpp"
#include "slipstream/server/order_event.hpp"
#include "slipstream/net/latency_recorder.hpp"


namespace Slipstream::Server {

    namespace {

        constexpr std::size_t NewOrderBufferSize = Codec::Constants::FrameHeaderBytes
            + Codec::MsgTraits<Messages::NewOrderBody>::body_len;

        constexpr std::size_t HeartbeatBufferSize = Codec::Constants::FrameHeaderBytes
            + Codec::MsgTraits<Messages::HeartbeatBody>::body_len;

        constexpr std::size_t SessionControlBufferSize = Codec::Constants::FrameHeaderBytes
            + Codec::MsgTraits<Messages::SessionControlBody>::body_len;

        template <std::size_t Capacity = Codec::DefaultCapacity>
        requires Codec::ValidCapacity<Capacity>
        struct ClientConnection {
            Net::TcpConnection connection;
            Codec::FrameAccumulator<Capacity> accumulator;
        };

        template <std::convertible_to<int>... Fds>
        constexpr std::array<pollfd, sizeof...(Fds)> CreatePollFileDescriptors(Fds... fds) {
            return {pollfd{.fd = static_cast<int>(fds), .events = POLLIN, .revents = 0}...};
        }

        [[nodiscard]] bool DrainConnectionBuffer(
            const Net::TcpConnection& connection,
            const std::chrono::milliseconds timeout = std::chrono::seconds(5)
            )
        {
            auto pollfds = CreatePollFileDescriptors(connection.Get());
            const auto deadline = std::chrono::steady_clock::now() + timeout;

            while (true) {

                // Past the deadline -> Return
                const std::int64_t time_remaining_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                    deadline - std::chrono::steady_clock::now()
                    ).count();
                if (time_remaining_ms <= 0) {
                    break;
                }
                // Poll -> 0 if timed out (true) and -1 on error (false)
                if (const int res = poll(pollfds.data(), std::size(pollfds), static_cast<int>(time_remaining_ms)); res <= 0) {

                    // Error Path -> -1 and not EINTR
                    if (res == -1) {
                        // Retry on EINTR
                        if (const int error_number = errno; error_number == EINTR) {
                            continue;
                        }

                        return false;
                    }

                    return true;
                }

                std::array<std::byte, Codec::DefaultCapacity> discard_buffer{};
                const auto receive_result = connection.Receive(discard_buffer);
                if (!receive_result.has_value()) {
                    Net::print_error(receive_result.error());
                    return false;
                }

                // Draining is done
                if (receive_result.value() == 0) {
                    break;
                }
            }

            return true;
        }

        enum class Outcome : std::uint8_t {
            Open = 1,
            PeerClosed = 2,
            Failed = 3,
        };



        [[nodiscard]] bool HasDataReceived(std::span<pollfd> pfds, const std::size_t index) {
            return pfds[index].revents & POLLIN;
        }

        [[nodiscard]] bool HasUserInput(std::span<pollfd> pfds, const std::size_t index) {
            return pfds[index].revents & (POLLIN | POLLHUP);
        }

        [[nodiscard]] bool HasError(std::span<pollfd> pfds) {
            return std::ranges::any_of(
                pfds, [](const pollfd& pfd) { return pfd.revents & POLLERR || pfd.revents & POLLNVAL; });
        }

        [[nodiscard]] std::optional<MarketData> ToMarketEvent(const Messages::Body& message) {
            if (const auto* quote = std::get_if<Messages::QuoteBody>(&message)) {
                return MarketData{*quote};
            }
            if (const auto* trade = std::get_if<Messages::TradeBody>(&message)) {
                return MarketData{*trade};
            }

            return std::nullopt;
        }


        [[nodiscard]] Outcome ReceiveAndDrain(
            const std::stop_token& stoken,
            ClientConnection<>& connection,
            Concurrency::SPSCQueue<MarketEvent>& market_event_queue,
            const std::int64_t arrived_at_ns)
        {
            using namespace Slipstream::Codec;

            auto buffer = connection.accumulator.GetFreeSpace();
            auto receive_result = connection.connection.Receive(buffer);

            if (!receive_result.has_value()) {
                print_error(receive_result.error());
                return Outcome::Failed;
            }

            const auto bytes_received = receive_result.value();

            // When peer closes recv() returns 0, so we exit gracefully
            if (bytes_received == 0) {
                return Outcome::PeerClosed;
            }

            connection.accumulator.SetBytesWritten(bytes_received);

            while (true) {
                auto read_result = connection.accumulator.GetFrame();
                // Error Occurred
                if (!read_result.has_value()) {
                    switch (const auto frame_read_error_result = read_result.error();
                            frame_read_error_result.frame_read_error) {
                        // We can recover from corrupted body
                        case FrameReadError::CorruptedBody:
                            continue;
                        // Otherwise close the connection
                        case FrameReadError::CloseConnection:
                            break;
                    }
                    print_error(read_result.error());
                    return Outcome::Failed;
                }

                const auto frame_value = read_result.value();
                // Break on std::nullopt
                if (!frame_value.has_value()) {
                    break;
                }

                const auto message = frame_value.value();
                if (const auto market_event = ToMarketEvent(message); market_event.has_value()) {
                    // Push-Retry Loop
                    while (!market_event_queue.push(MarketEvent{.event = market_event.value(), .arrived_at_ns = arrived_at_ns})) {
                        // If business thread dies, queue will fill up and this will loop forever
                        if (stoken.stop_requested()) {
                            return Outcome::Failed;
                        }
                    }
                }

            }

            return Outcome::Open;
        }

        [[nodiscard]] Outcome SendHeartbeat(const Net::TcpConnection& oe_client) {
            using namespace Slipstream::Messages;
            using u64_ns = std::chrono::duration<std::uint64_t, std::nano>;

            const HeartbeatBody heartbeat_body{
                .ts_ns = std::chrono::duration_cast<u64_ns>(std::chrono::system_clock::now().time_since_epoch()).count(),
            };

            std::array<std::byte, HeartbeatBufferSize> buffer{};
            const std::span buffer_view{buffer};
            const std::size_t bytes_written = Codec::Encode(heartbeat_body, buffer_view);

            if (const auto send_error = oe_client.Send(buffer_view.first(bytes_written)); send_error.has_value()) {
                Net::print_error(send_error.value());
                return Outcome::Failed;
            }

            return Outcome::Open;

        }

        [[nodiscard]] Outcome SendSessionControl(
            const Net::TcpConnection& oe_client,
            const Messages::SessionState& session_state)
        {
            using namespace Slipstream::Messages;
            using u64_ns = std::chrono::duration<std::uint64_t, std::nano>;

            const SessionControlBody session_control_body{
                .ts_ns = std::chrono::duration_cast<u64_ns>(
                    std::chrono::system_clock::now().time_since_epoch())
                .count(),
                .state = session_state,
            };

            std::array<std::byte, SessionControlBufferSize> buffer{};
            const std::span buffer_view{buffer};
            const std::size_t bytes_written = Codec::Encode(session_control_body, buffer_view);

            if (const auto send_error = oe_client.Send(buffer_view.first(bytes_written)); send_error.has_value()) {
                Net::print_error(send_error.value());
                return Outcome::Failed;
            }

            return Outcome::Open;

        }

        [[nodiscard]] Outcome ProcessOrders(
            Net::TcpConnection& oe_client,
            Concurrency::SPSCQueue<OrderEvent>& order_queue,
            Net::LatencyRecorder& latency_recorder)
        {
            using namespace Slipstream::Messages;

            OrderEvent order_event{};

            while (true)
            {
                // If the order_queue is empty we can return
                if (const bool pop_result = order_queue.pop(order_event); !pop_result) {
                    break;
                }

                // Create a buffer of exact wire-size and encode
                std::array<std::byte, NewOrderBufferSize> buffer{};
                const std::span buffer_view{buffer};
                const std::size_t bytes_written = Codec::Encode(order_event.order, buffer_view);

                // Send the first bytes_written bytes
                if (auto send_error = oe_client.Send(buffer_view.first(bytes_written)); send_error.has_value()) {
                    Net::print_error(send_error.value());
                    return Outcome::Failed; // Failed or Peer Closed???
                }

                const std::int64_t sent_at_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now().time_since_epoch()
                ).count();

                latency_recorder.Insert(sent_at_ns - order_event.arrived_at_ns);

            }

            return Outcome::Open;
        }

        [[nodiscard]] bool FlushOrdersAndCloseOe(
            std::atomic<bool>& business_alive,
            ClientConnection<>& oe_client,
            Concurrency::SPSCQueue<OrderEvent>& order_queue,
            Net::LatencyRecorder& latency_recorder
            )
        {

            // Drain Orders -> Check Flag -> Drain Again (if true) -> close
            while (true)
            {
                const bool should_stop = !business_alive.load(std::memory_order_acquire);

                switch (ProcessOrders(oe_client.connection, order_queue, latency_recorder)) {
                    case Outcome::Open:
                        break;
                    case Outcome::Failed:
                        return false;
                    case Outcome::PeerClosed:
                        return true;
                }

                if (should_stop) {
                    break;
                }
            }
            // Call Shutdown with SHUT_WR to send FIN after final NewOrder's are sent, so OE Client reads
            // all of them.
            if (const auto shutdown_error = oe_client.connection.Shutdown(SHUT_WR); shutdown_error.has_value()) {
                Net::print_error(shutdown_error.value());
                return false;
            }

            // Drain the remainder of the oe_client's buffer (otherwise calling close() on non-empty
            // socket buffer sends RST (which might cause OE Client to discard NewOrders)
            if (const bool drain_success = DrainConnectionBuffer(oe_client.connection); !drain_success) {
                return false;
            }

            return true;
        }

        [[nodiscard]] Outcome HandleUserInput(
            const std::stop_token& stoken,
            Concurrency::SPSCQueue<MarketEvent>& market_event_queue,
            const std::int64_t arrived_at_ns,
            const Net::TcpConnection& oe_client,
            Messages::SessionState& current_session_state,
            LineBuffer& line_buffer,
            pollfd& stdin_fd)
        {
            // Error (Read Failed / End of File)
            if (auto read_result = line_buffer.Read(); !read_result.has_value()) {
                // handle error
                const auto error = read_result.error();
                print_error(error);
                switch (error) {
                    case LineParseError::ReadFailed:
                        return Outcome::Failed;
                    case LineParseError::EndOfFile:
                        stdin_fd.fd = -1;
                        return Outcome::PeerClosed;
                    default:
                        // Read() can only return ReadFailed or EndOfFile
                        std::unreachable();
                }
            }

            while (true) {

                auto next_command_result = line_buffer.NextCommand();

                // Returns null
                if (next_command_result.has_value() && !next_command_result.value().has_value()) {
                    break;
                }

                // Error (Unknown Command / Line Too Long) -> continue draining
                if (!next_command_result.has_value()) {
                    print_error(next_command_result.error());
                    continue;
                }

                auto command = next_command_result.value().value();

                if (!TryTransitionState(current_session_state, command)) {
                    continue;
                }

                if (const auto send_outcome = SendSessionControl(oe_client,current_session_state);
                    send_outcome == Outcome::Failed)
                {
                    return Outcome::Failed;
                }

                const MarketEvent market_data{
                    .event = current_session_state,
                    .arrived_at_ns = arrived_at_ns,
                };

                // Push-Retry in case Queue full
                while (!market_event_queue.push(market_data)) {

                    if (stoken.stop_requested()) {
                        return Outcome::Failed;
                    }
                }

            }

            return Outcome::Open;
        }

    }  // namespace

    std::expected<Net::Listener, int> InitializeListener(const char* host, const std::uint16_t port) {
        using namespace Slipstream::Net;

        auto listener_init_result = Listener::Create(host, port);
        if (!listener_init_result.has_value()) {
            const auto listener_init_error = listener_init_result.error();
            print_error(listener_init_error);
            return std::unexpected{EXIT_FAILURE};
        }

        return std::move(listener_init_result.value());
    }

    int RunNetworkHandler(
        const Net::Listener& md_listener,
        const Net::Listener& oe_listener,
        ThreadChannels& thread_channels,
        Net::LatencyRecorder& latency_recorder
        )
    {
        using namespace Slipstream::Net;
        using namespace Slipstream::Codec;
        using ns = std::chrono::nanoseconds;

        auto& market_event_queue = thread_channels.market_event_queue;
        auto& order_queue = thread_channels.order_queue;
        auto& stop_source = thread_channels.stop_source;
        auto& business_alive = thread_channels.business_alive;
        auto& network_alive = thread_channels.network_alive;

        // Automatically sets consumer_alive -> false on all exit paths
        auto on_exit = [&stop_source, &network_alive] noexcept {
            stop_source.request_stop();
            network_alive.store(false, std::memory_order_release);
        };
        ScopeExit scope_exit_guard{on_exit};

        // Setup MD / OE Client Connections
        auto md_accept_result = md_listener.Accept();
        if (!md_accept_result.has_value()) {
            print_error(md_accept_result.error());
            return EXIT_FAILURE;
        }

        ClientConnection md_client{
            .connection = std::move(md_accept_result.value()),
            .accumulator = FrameAccumulator{},
        };

        auto oe_accept_result = oe_listener.Accept();
        if (!oe_accept_result.has_value()) {
            print_error(oe_accept_result.error());
            return EXIT_FAILURE;
        }

        ClientConnection oe_client{
            .connection = std::move(oe_accept_result.value()),
            .accumulator = FrameAccumulator{},
        };

        // Set Up the Poll File Descriptors
        auto pfds = CreatePollFileDescriptors(
            md_client.connection.Get(),
            oe_client.connection.Get(),
            STDIN_FILENO);

        static constexpr int MD_CLIENT_INDEX = 0;
        static constexpr int OE_CLIENT_INDEX = 1;
        static constexpr int STDIN_INDEX = 2;

        auto md_client_outcome{Outcome::Open};
        auto oe_client_outcome{Outcome::Open};

        const std::stop_token stoken = stop_source.get_token();

        Messages::SessionState session_state{Messages::SessionState::Open};
        LineBuffer line_buffer{STDIN_FILENO};

        constexpr int time_out{0};
        std::int64_t previous_time = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();

        while (true) {

            if (const int return_code = poll(pfds.data(), std::size(pfds), time_out); return_code == -1) {
                // Retry on EINTR
                if (const int error_number = errno; error_number == EINTR) {
                    continue;
                }
                // If poll() returns with anything other than EINTR signal to business thread to shut down.
                return EXIT_FAILURE;
            }

            // Check the flag every time poll() wakes up, business thread failed means something went wrong
            if (stop_source.stop_requested()) {
                return EXIT_FAILURE;
            }

            // POLLERR on one of the sockets
            if (HasError(pfds)) {
                return EXIT_FAILURE;
            }

            const std::int64_t arrived_at_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now().time_since_epoch()
                ).count();

            if (HasDataReceived(pfds, MD_CLIENT_INDEX)) {
                md_client_outcome = ReceiveAndDrain(stoken,md_client, market_event_queue, arrived_at_ns);
            }
            if (HasDataReceived(pfds, OE_CLIENT_INDEX)) {
                // Handle OE Data
                oe_client_outcome = ReceiveAndDrain(stoken,oe_client,market_event_queue, arrived_at_ns);
                previous_time = arrived_at_ns;
            }

            if (pfds[STDIN_INDEX].fd != -1 && HasUserInput(pfds, STDIN_INDEX)) {

                switch (HandleUserInput(stoken,market_event_queue, arrived_at_ns ,oe_client.connection, session_state, line_buffer, pfds[STDIN_INDEX])) {
                    case Outcome::Open:
                        break;
                    case Outcome::Failed:
                        return EXIT_FAILURE;
                    case Outcome::PeerClosed:
                        break;
                }
            }

            // If either client Failed return a failure and alert the business thread to stop
            if (oe_client_outcome == Outcome::Failed || md_client_outcome == Outcome::Failed) {
                return EXIT_FAILURE;
            }

            // If OE Client closes -> Graceful shutdown
            if (oe_client_outcome == Outcome::PeerClosed) {
                return EXIT_SUCCESS;
            }

            // Heartbeat / Staleness check
            if (const std::int64_t elapsed_s = std::chrono::duration_cast<std::chrono::seconds>(ns{arrived_at_ns} - ns{previous_time}).count();
                elapsed_s >= 5)
            {
                std::println(stderr, "WARNING: 5 seconds elapsed since last message received.");
                switch (SendHeartbeat(oe_client.connection)) {
                    case Outcome::Open:
                            previous_time = arrived_at_ns;
                            break;
                        case Outcome::Failed:
                            return EXIT_FAILURE;
                        case Outcome::PeerClosed:
                            return EXIT_SUCCESS;
                    }
            }

            // When MD Client closes -> send all remaining NewOrders to OE before shutdown
            if (md_client_outcome == Outcome::PeerClosed || session_state == Messages::SessionState::Close) {

                // Request Business thread to stop
                stop_source.request_stop();

                const bool close_succeeded = FlushOrdersAndCloseOe(business_alive, oe_client,order_queue,latency_recorder);
                return close_succeeded ? EXIT_SUCCESS : EXIT_FAILURE;

            }

            // Send NewOrders -> OE_Client (after socket checks to avoid sending on dead socket)
            switch (ProcessOrders(oe_client.connection, order_queue, latency_recorder)) {
                case Outcome::Open:
                    break;
                case Outcome::Failed:
                    return EXIT_FAILURE;
                case Outcome::PeerClosed:
                    return EXIT_SUCCESS;
            }

        }

        return EXIT_SUCCESS;
    }
}  // namespace Slipstream::Server
