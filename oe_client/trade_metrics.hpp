#pragma once

#include <cstdint>

namespace OEClient {

    struct TradeMetrics {
        std::int64_t trade_id;
        std::int64_t send_time;
    };

}
