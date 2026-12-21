#pragma once

#include <cstdint>

#include "slipstream/messages/gcmd.hpp"
#include "slipstream/messages/gcoe.hpp"

namespace Slipstream::Server {

    /*
     * *_notional is in fixed-point price units (10^4) * qty AND overflow checked
     * market_qty is session wide VWAP denominator
     * Buy / Sell sums cover all our trades (accepted and rejected)
     * "?" trades are counted but kept out of the sums
     */
    struct SessionStats {
        std::int64_t market_qty{0};
        std::int64_t quote_notional{0};
        std::int64_t buy_notional{0};
        std::int64_t buy_qty{0};
        std::int64_t sell_notional{0};
        std::int64_t sell_qty{0};
        std::uint64_t accepted_count{0};
        std::uint64_t rejected_count{0};
        std::uint64_t unknown_side_count{0};
        // Snapshots taken at last trade for Execution Report's participation cap
        std::int64_t window_traded_qty{0};
        std::int64_t window_quoted_qty{0};

        // Handles trades during HALT Session Control which dont receive NewOrders
        std::int64_t halted_trade_counter{0};

        bool operator==(const SessionStats&) const = default;
    };

    [[nodiscard]] bool CheckedAdd(
        SessionStats& session_stats,
        std::int64_t SessionStats::*notional_member_ptr,
        std::int64_t amount);

    [[nodiscard]] bool UpdateQuoteStats(SessionStats& session_stats, const Messages::QuoteBody& quote);
    [[nodiscard]] bool UpdateTradeStats(SessionStats& session_stats, const Messages::NewOrderBody& order);
    void HandleUnknownAggressor(SessionStats& session_stats);

}
