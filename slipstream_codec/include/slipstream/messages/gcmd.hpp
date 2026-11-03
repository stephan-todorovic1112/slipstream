#pragma once
#include <cstdint>

namespace Slipstream::Messages {

    enum class Aggressor : char {
        Buyer = 'B',
        Seller = 'S',
        Unknown = '?',
    };

    enum class SessionState : std::uint8_t {
        Open = 0,
        Halt = 1,
        Close = 2,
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
        std::int64_t trade_id;
    };

    struct HeartbeatBody {
        std::uint64_t ts_ns;
    };

    struct SessionControlBody {
        std::uint64_t ts_ns;
        SessionState state;
    };
}  // namespace Slipstream::Messages
