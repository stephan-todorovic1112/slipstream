#pragma once

#include <atomic>
#include <expected>
#include <stop_token>

#include "slipstream/net/listener.hpp"
#include "slipstream/concurrency/spsc_queue.hpp"
#include "slipstream/server/market_event.hpp"
#include "slipstream/messages/gcoe.hpp"


namespace Slipstream::Server {

    [[nodiscard]] std::expected<Net::Listener, int> InitializeListener(const char* host, const std::uint16_t port);
    int RunNetworkHandler(
        std::stop_source stop_source,
        const Net::Listener& md_listener,
        const Net::Listener& oe_listener,
        Concurrency::SPSCQueue<MarketEvent>& market_event_queue,
        Concurrency::SPSCQueue<Messages::NewOrderBody>& order_queue,
        std::atomic<bool>& business_alive,
        std::atomic<bool>& network_alive
        );

}
