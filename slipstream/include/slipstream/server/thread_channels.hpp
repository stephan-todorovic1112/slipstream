#pragma once

#include <atomic>
#include <stop_token>

#include "slipstream/concurrency/spsc_queue.hpp"
#include "slipstream/server/market_event.hpp"
#include "slipstream/messages/gcoe.hpp"

namespace Slipstream::Server {

    /*
     * Contains SPSC Queues for Market Events (Quotes / Trades) and NewOrders
     * Stop Source for requesting shutdowns
     * and atomic flags to check if the other is still alive
     */
    struct ThreadChannels {
        Concurrency::SPSCQueue<MarketEvent> market_event_queue{};
        Concurrency::SPSCQueue<Messages::NewOrderBody> order_queue{};
        std::stop_source stop_source{};
        std::atomic<bool> business_alive{true};
        std::atomic<bool> network_alive{true};
    };

}
