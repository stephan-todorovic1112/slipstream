#pragma once

#include "slipstream/server/market_event.hpp"
#include "slipstream/concurrency/spsc_queue.hpp"

namespace Slipstream::Server {

    int RunBusinessHandler(Concurrency::SPSCQueue<MarketEvent>& queue);

}
