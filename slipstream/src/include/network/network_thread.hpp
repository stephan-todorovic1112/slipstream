#pragma once

#include <poll.h>

#include <algorithm>
#include <cstdint>
#include <expected>
#include <utility>

#include "slipstream/net/listener.hpp"
#include "slipstream/net/tcp_connection.hpp"
#include "slipstream/net/tcp_error_result.hpp"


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

        while (true) {
            while (poll(pfds, std::size(pfds), -1) != -1) {

                // POLLERR on one of the sockets
                if (has_error()) {
                    return EXIT_FAILURE;
                }

                if (data_received(0)) {
                    // Handle MD Data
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
