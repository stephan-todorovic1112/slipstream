#pragma once

#include <cstdint>
#include <cstring>
#include <string_view>
#include <utility>

#include "slipstream/messages/symbol.hpp"

namespace Slipstream::Messages {

    enum class Aggressor : char {
        Buyer = 'B',
        Seller = 'S',
        Unknown = '?',
    };

    constexpr std::size_t SessionStateCount = 3;

    enum class SessionState : std::uint8_t {
        Open = 0,
        Halt = 1,
        Close = 2,
    };

    static_assert(SessionStateCount == std::to_underlying(SessionState::Close) + 1);

    [[nodiscard]] constexpr std::string_view describe(const SessionState session_state) noexcept {
        using enum SessionState;

        switch (session_state) {
            case Open:    return "open";
            case Halt:    return "halt";
            case Close:   return "close";
        }
        return "unknown state";
    }

    struct QuoteBody {
        char symbol[SymbolFieldMaxSize];
        std::uint64_t ts_ns;
        std::uint32_t bid_qty;
        std::int64_t bid_px;
        std::uint32_t ask_qty;
        std::int64_t ask_px;

        bool operator==(const QuoteBody&) const = default;
    };

    struct TradeBody {
        char symbol[SymbolFieldMaxSize];
        std::uint64_t ts_ns;
        std::uint32_t qty;
        std::int64_t px;
        Aggressor aggressor;
        std::int64_t trade_id;

        bool operator==(const TradeBody&) const = default;
    };

    struct HeartbeatBody {
        std::uint64_t ts_ns;

        bool operator==(const HeartbeatBody&) const = default;
    };

    struct SessionControlBody {
        std::uint64_t ts_ns;
        SessionState state;

        bool operator==(const SessionControlBody&) const = default;
    };
}  // namespace Slipstream::Messages
