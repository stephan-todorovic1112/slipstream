#pragma once
#include <cstdint>

enum class OrderStatus : char {
    ACCEPTED = 'A',
    REJECTED = 'R',
};

enum class Side : char {
    BUY = 'B',
    SELL = 'S',
};

enum class ReportStatus : std::uint8_t {
    ACK = 0,
    FILL = 1,
    PARTIAL = 2,
    REJECT = 3,
};

enum class ReasonCode : std::uint8_t {
    NONE = 0,
    RISK = 1,
    PRICE = 2,
    SIZE = 3,
    THROTTLE = 4,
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
};

struct ExecReportBody {
    std::uint64_t client_order_id;
    std::uint64_t ts_ns;
    ReportStatus status;
    std::uint32_t filled_qty;
    std::int64_t avg_px;
    ReasonCode reason_code;
};