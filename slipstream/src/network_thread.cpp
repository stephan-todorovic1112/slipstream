#include "slipstream/server/network_thread.hpp"

#include <poll.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <concepts>
#include <condition_variable>
#include <cstdint>
#include <expected>
#include <future>
#include <iostream>
#include <optional>
#include <span>
#include <stop_token>
#include <type_traits>
#include <utility>
#include <variant>

#include "slipstream/codec/encoder.hpp"
#include "slipstream/codec/frame_accumulator.hpp"
#include "slipstream/codec/frame_header.hpp"
#include "slipstream/codec/msg_traits.hpp"
#include "slipstream/concurrency/spsc_queue.hpp"
#include "slipstream/net/listener.hpp"
#include "slipstream/net/tcp_connection.hpp"
#include "slipstream/net/tcp_error_result.hpp"
#include "slipstream/server/market_event.hpp"

namespace Slipstream::Server {

    namespace {

        constexpr std::size_t NewOrderBufferSize = Codec::Constants::FrameHeaderBytes
            + Codec::MsgTraits<Messages::NewOrderBody>::body_len;

        template <std::size_t Capacity = Codec::DefaultCapacity>
        requires Codec::ValidCapacity<Capacity>
        struct ClientConnection {
            Net::TcpConnection connection;
            Codec::FrameAccumulator<Capacity> accumulator;
        };

        enum class Outcome : std::uint8_t {
            Open = 1,
            PeerClosed = 2,
            Failed = 3,
        };

        template <std::convertible_to<int>... Fds>
        constexpr std::array<pollfd, sizeof...(Fds)> CreatePollFileDescriptors(Fds... fds) {
            return {pollfd{.fd = static_cast<int>(fds), .events = POLLIN, .revents = 0}...};
        }

        [[nodiscard]] bool HasDataReceived(std::span<pollfd> pfds, const std::size_t index) {
            return pfds[index].revents & POLLIN;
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

        [[nodiscard]] Outcome ProcessNewOrder(
            Net::TcpConnection& oe_client,
            Concurrency::SPSCQueue<Messages::NewOrderBody>& order_queue)
        {
            using namespace Slipstream::Messages;

            NewOrderBody order{};
            while (true)
            {
                // If the order_queue is empty we can return
                if (const bool pop_result = order_queue.pop(order); !pop_result) {
                    break;
                }

                // Create a buffer of exact wire-size and encode
                std::array<std::byte, NewOrderBufferSize> buffer{};
                const std::span buffer_view{buffer};
                const std::size_t bytes_written = Codec::Encode(order, buffer_view);

                // Send the first bytes_written bytes
                if (auto send_error = oe_client.Send(buffer_view.first(bytes_written)); send_error.has_value()) {
                    Net::print_error(send_error.value());
                    return Outcome::Failed; // Failed or Peer Closed???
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
        std::stop_source stop_source,
        const Net::Listener& md_listener,
        const Net::Listener& oe_listener,
        Concurrency::SPSCQueue<MarketEvent>& market_event_queue,
        [[maybe_unused]]Concurrency::SPSCQueue<Messages::NewOrderBody>& order_queue
        )
    {
        using namespace Slipstream::Net;
        using namespace Slipstream::Codec;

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
        auto pfds = CreatePollFileDescriptors(md_client.connection.Get(), oe_client.connection.Get());

        static constexpr int MD_CLIENT_INDEX = 0;
        static constexpr int OE_CLIENT_INDEX = 1;

        auto md_client_outcome{Outcome::Open};
        auto oe_client_outcome{Outcome::Open};

        const std::stop_token stoken = stop_source.get_token();

        constexpr int time_out{0};

        while (true) {
            while (poll(pfds.data(), std::size(pfds), time_out) != -1)
            {
                // Check the flag every time poll() wakes up, business thread failed means something went wrong
                if (stop_source.stop_requested()) {
                    return EXIT_FAILURE;
                }

                // POLLERR on one of the sockets
                if (HasError(pfds)) {
                    stop_source.request_stop();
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
                }

                // If either client Failed return a failure and alert the business thread to stop
                if (oe_client_outcome == Outcome::Failed || md_client_outcome == Outcome::Failed) {
                    stop_source.request_stop();
                    return EXIT_FAILURE;
                }

                // Gracefully shutdown if either client closed the connection.
                if (oe_client_outcome == Outcome::PeerClosed || md_client_outcome == Outcome::PeerClosed) {
                    stop_source.request_stop();
                    return EXIT_SUCCESS;
                }

                // Send NewOrders -> OE_Client (after socket checks to avoid sending on dead socket)
                switch (ProcessNewOrder(oe_client.connection, order_queue)) {
                    case Outcome::Open:
                        break;
                    case Outcome::Failed:
                        stop_source.request_stop();
                        return EXIT_FAILURE;
                    case Outcome::PeerClosed:
                        stop_source.request_stop();
                        return EXIT_SUCCESS;
                }
            }

            if (const int error_number = errno; error_number == EINTR) {
                continue;
            }
            // If poll() returns with anything other than EINTR signal to business thread to shut down.
            stop_source.request_stop();
            return EXIT_FAILURE;
        }

        return EXIT_SUCCESS;
    }
}  // namespace Slipstream::Server
