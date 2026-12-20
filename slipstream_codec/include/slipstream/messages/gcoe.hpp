#pragma once

#include <cstdint>
#include "slipstream/messages/symbol.hpp"

namespace Slipstream::Messages {

    enum class OrderStatus : char {
        Accepted = 'A',
        Rejected = 'R',
    };

    enum class Side : char {
        Buy = 'B',
        Sell = 'S',
    };

    enum class ReportStatus : std::uint8_t {
        Ack = 0,
        Fill = 1,
        Partial = 2,
        Reject = 3,
    };

    enum class ReasonCode : std::uint8_t {
        None = 0,
        Risk = 1,
        Price = 2,
        Size = 3,
        Throttle = 4,
    };

    struct NewOrderBody {
        std::uint64_t client_order_id;
        char symbol[12];
        OrderStatus status;
        std::uint64_t ts_ns;
        std::int64_t trade_id;
        Side side;
        std::uint32_t qty;
        std::int64_t limit_px;

        bool operator==(const NewOrderBody&) const = default;
    };

    struct ExecReportBody {
        std::uint64_t client_order_id;
        std::uint64_t ts_ns;
        ReportStatus status;
        std::uint32_t filled_qty;
        std::int64_t avg_px;
        ReasonCode reason_code;

        bool operator==(const ExecReportBody&) const = default;
    };

}  // namespace Slipstream::Messages
