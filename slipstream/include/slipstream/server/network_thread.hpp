#pragma once

#include <cstdint>
#include <expected>
#include <variant>

#include "slipstream/net/listener.hpp"
#include "slipstream/net/tcp_error_result.hpp"


namespace Slipstream::Server {

    [[nodiscard]] std::expected<Net::Listener, int> InitializeListener(const char* host, const std::uint16_t port);
    int RunNetworkHandler(const Net::Listener& md_listener, const Net::Listener& oe_listener);

}
