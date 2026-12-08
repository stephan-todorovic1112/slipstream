#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "slipstream/server/market_event.hpp"
#include "slipstream/concurrency/spsc_queue.hpp"

namespace Slipstream::Server {

    int RunBusinessHandler(Concurrency::SPSCQueue<MarketEvent>& queue,
                           std::string_view symbol,
                           std::size_t buffer_capacity,
                           std::int64_t window_ns);

}
