#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <stop_token>
#include <string_view>

#include "slipstream/server/market_event.hpp"
#include "slipstream/concurrency/spsc_queue.hpp"
#include "slipstream/messages/gcoe.hpp"

namespace Slipstream::Server {

    int RunBusinessHandler(
        std::stop_source stop_source,
        Concurrency::SPSCQueue<MarketEvent>& market_event_queue,
        Concurrency::SPSCQueue<Messages::NewOrderBody>& order_queue,
        std::string_view symbol,
        std::size_t buffer_capacity,
        std::int64_t window_ns,
        std::atomic<bool>& business_alive,
        std::atomic<bool>& network_alive
        );

}
