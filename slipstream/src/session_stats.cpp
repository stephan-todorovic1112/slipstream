
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <print>
#include <span>
#include <string_view>

#include "slipstream/server/session_stats.hpp"
#include "slipstream/messages/gcmd.hpp"
#include "slipstream/messages/gcoe.hpp"

namespace Slipstream::Server {

    namespace {
        constexpr std::size_t SymbolFieldMaxSize = 12;

        std::string_view FormatSymbol(const std::span<const char, SymbolFieldMaxSize> symbol) {
            return std::string_view{symbol.data(), strnlen( symbol.data(), symbol.size())};
        }

        void UpdateSideCount(SessionStats& session_stats, const Messages::OrderStatus order_status) {
            switch (order_status) {
                case Messages::OrderStatus::Accepted:
                    session_stats.accepted_count += 1;
                    break;
                case Messages::OrderStatus::Rejected:
                    session_stats.rejected_count += 1;
                    break;
            }
        }
    }

    void HandleUnknownAggressor(SessionStats& session_stats) {
        session_stats.unknown_side_count += 1;
    }

    bool CheckedAdd(SessionStats& session_stats,
        std::int64_t SessionStats::*notional_member_ptr,
        const std::int64_t amount)
    {
        assert(amount >= 0);

        if (session_stats.*notional_member_ptr <= std::numeric_limits<std::int64_t>::max() - amount) {
            session_stats.*notional_member_ptr += amount;
            return true;
        }

        return false;
    }

    bool UpdateQuoteStats(SessionStats& session_stats, const Messages::QuoteBody& quote) {

        const std::int64_t amount = (quote.bid_px * quote.bid_qty) + (quote.ask_px * quote.ask_qty);
        if (const bool succeeded = CheckedAdd(session_stats,&SessionStats::quote_notional, amount); !succeeded) {
            std::println(stderr, "Quote for {} at time_ns {}, caused overflow on notional {}, with amount {}",
                FormatSymbol(quote.symbol), quote.ts_ns, session_stats.quote_notional, amount);
            return false;
        }

        session_stats.market_qty += (quote.bid_qty + quote.ask_qty);

        return true;
    }

    bool UpdateTradeStats(
        SessionStats& session_stats,
        const Messages::NewOrderBody& order)
    {

        std::int64_t SessionStats::*notional_member_ptr{nullptr};
        std::int64_t SessionStats::*qty_member_ptr{nullptr};

        switch (order.side) {
            case Messages::Side::Buy:
                qty_member_ptr = &SessionStats::buy_qty;
                notional_member_ptr = &SessionStats::buy_notional;
                break;
            case Messages::Side::Sell:
                qty_member_ptr = &SessionStats::sell_qty;
                notional_member_ptr = &SessionStats::sell_notional;
                break;
        }

        // MapAgressorToSide guarantees Buy or sell. If we get some other enum value, a dereference is UB
        assert(notional_member_ptr != nullptr);
        assert(qty_member_ptr != nullptr);

        const std::int64_t amount = order.limit_px * order.qty;
        if (const bool succeeded = CheckedAdd(session_stats, notional_member_ptr, amount); !succeeded) {
            std::println(stderr, "Trade for {} with Id : {}, caused overflow on notional {}, with amount {}",
                FormatSymbol(order.symbol),order.trade_id, session_stats.*notional_member_ptr, amount);
            return false;
        }


        session_stats.*qty_member_ptr += order.qty;
        UpdateSideCount(session_stats, order.status);

        return true;
    };
}
