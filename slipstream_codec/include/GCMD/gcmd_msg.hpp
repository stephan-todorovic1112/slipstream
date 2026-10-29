#pragma once
#include <cstdint>

enum class Aggressor : char {
    BUYER = 'B',
    SELLER = 'S',
    UNKNOWN = '?',
};

enum class State : std::uint8_t {
    OPEN = 0,
    HALT = 1,
    CLOSE = 2,
};


struct QuoteBody {
    char symbol[12];
    std::uint64_t ts_ns;
    std::uint32_t bid_qty;
    std::int64_t bid_px;
    std::uint32_t ask_qty;
    std::int64_t ask_px;
};

struct TradeBody {
    char symbol[12];
    std::uint64_t ts_ns;
    std::uint32_t qty;
    std::int64_t px;
    Aggressor aggressor;
    std::int64_t id;
};

struct HeartbeatBody {
    std::uint64_t ts_ns;
};

struct SessionControlBody {
    std::uint64_t ts_ns;
    State state;
};