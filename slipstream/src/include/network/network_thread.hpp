#pragma once

#include <poll.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <iostream>
#include <utility>
#include <variant>

#include "slipstream/net/listener.hpp"
#include "slipstream/net/tcp_connection.hpp"
#include "slipstream/net/tcp_error_result.hpp"
#include "slipstream/codec/frame_accumulator.hpp"


namespace Slipstream::Network {

    [[nodiscard]] inline std::expected<Net::Listener, int> InitializeListener(const char* host, const std::uint16_t port) {
        using namespace Slipstream::Net;

        auto listener_init_result = Listener::Create(host, port);
        if (!listener_init_result.has_value()) {
            const auto listener_init_error = listener_init_result.error();
            print_error(listener_init_error);
            return std::unexpected{EXIT_FAILURE};
        }

        return std::move(listener_init_result.value());

    }



    inline int RunNetworkHandler(const Net::Listener& md_listener, const Net::Listener& oe_listener) {
        using namespace Slipstream::Net;
        using namespace Slipstream::Codec;

        auto md_accept_result = md_listener.Accept();
        if (!md_accept_result.has_value()) {
            print_error(md_accept_result.error());
            return EXIT_FAILURE;
        }

        auto md_client = std::move(md_accept_result.value());

        auto oe_accept_result = oe_listener.Accept();
        if (!oe_accept_result.has_value()) {
            print_error(oe_accept_result.error());
            return EXIT_FAILURE;
        }

        auto oe_client = std::move(oe_accept_result.value());

        pollfd pfds[2];
        pfds[0].fd = md_client.Get();
        pfds[0].events = POLLIN;
        pfds[1].fd = oe_client.Get();
        pfds[1].events = POLLIN;

        auto data_received = [&pfds](int i) {return pfds[i].revents & POLLIN;};
        auto has_error = [&pfds] {
            return std::ranges::any_of(pfds,[](pollfd& pfd){return pfd.revents & POLLERR || pfd.revents & POLLNVAL;});
        };

        auto has_hangup= [&pfds] {
            return std::ranges::any_of(pfds,[](pollfd& pfd){return pfd.revents & POLLHUP;});
        };

        FrameAccumulator quote_accumulator{};
        FrameAccumulator trade_accumulator{};

        while (true) {
            while (poll(pfds, std::size(pfds), -1) != -1) {

                // POLLERR on one of the sockets
                if (has_error()) {
                    return EXIT_FAILURE;
                }

                if (data_received(0)) {
                    // Handle MD Data
                    auto buffer = quote_accumulator.GetFreeSpace();
                    auto receive_result = md_client.Receive(buffer);
                    if (!receive_result.has_value()) {
                        print_error(receive_result.error());
                        return EXIT_FAILURE;
                    }

                    const auto bytes_received = receive_result.value();

                    // When peer closes recv() returns 0, so we exit gracefully
                    if (bytes_received == 0) {
                        return EXIT_SUCCESS;
                    }
                    quote_accumulator.SetBytesWritten(bytes_received);

                    while (true) {
                        auto read_result = quote_accumulator.GetFrame();
                        // Error Occurred
                        if (!read_result.has_value()) {
                            switch (const auto frame_read_error_result = read_result.error(); frame_read_error_result.frame_read_error) {
                                // We can recover from corrupted body
                                case FrameReadError::CorruptedBody:
                                    continue;
                                // Otherwise close the connection
                                case FrameReadError::CloseConnection:
                                    break;
                            }
                            print_error(read_result.error());
                            return EXIT_FAILURE;
                        }

                        const auto frame_value = read_result.value();
                        // Break on std::nullopt
                        if (!frame_value.has_value()) {
                            break;
                        }

                        const auto frame = frame_value.value();

                        // Print ts for now
                        std::cout << std::visit([](auto& alternative) {
                             return alternative.ts_ns;
                        },frame) << "\n";
                    }

                }
                if (data_received(1)) {
                    // Handle OE Data
                }

                // Client closed the connection
                if (has_hangup()) {
                    return EXIT_SUCCESS;
                }


            }

            if (const int error_number = errno; error_number == EINTR) {
                continue;
            }

            return EXIT_FAILURE;
        }


        return EXIT_SUCCESS;
    }
}
