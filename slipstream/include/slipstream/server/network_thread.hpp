#pragma once

#include <expected>

#include "slipstream/net/listener.hpp"
#include "slipstream/concurrency/spsc_queue.hpp"
#include "slipstream/server/market_event.hpp"


namespace Slipstream::Server {

    [[nodiscard]] std::expected<Net::Listener, int> InitializeListener(const char* host, const std::uint16_t port);
    int RunNetworkHandler(const Net::Listener& md_listener, const Net::Listener& oe_listener, Concurrency::SPSCQueue<MarketEvent>& queue);

}
