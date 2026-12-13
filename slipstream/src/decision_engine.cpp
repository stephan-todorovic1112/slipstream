

#include <cstdint>
#include <cassert>

#include "slipstream/messages/gcoe.hpp"
#include "slipstream/messages/gcmd.hpp"

#include "slipstream/server/window_payloads.hpp"
#include "slipstream/server/rolling_window.hpp"
#include "slipstream/server/rolling_vwap.hpp"
#include "slipstream/server/l1_book.hpp"
#include "slipstream/server/strategy.hpp"
#include "slipstream/server/decision_engine.hpp"



namespace Slipstream::Server {

    bool TradeCreatedAlpha(const std::int64_t band_bps, const std::int64_t vwap, const Messages::TradeBody& trade)
    {
        if (trade.aggressor == Messages::Aggressor::Buyer) {
            return trade.px * Strategy::BandScale <= vwap * (Strategy::BandScale - band_bps);
        }

        if (trade.aggressor == Messages::Aggressor::Seller) {
            return trade.px * Strategy::BandScale >= vwap * (Strategy::BandScale + band_bps);
        }

        return false;
    }

    Messages::OrderStatus DecideOrderStatus(
            const Strategy& strategy,
            const Messages::TradeBody& trade,
            EngineState& business_state,
            const std::int64_t arrived_at_ns
            )
    {
        // Reject if full window has not elapsed OR if there are less than minimum quotes in current window
        if (!business_state.has_full_window_elapsed || business_state.rolling_vwap.Count(arrived_at_ns) < MinimumValidVwapWindowSize) {
            return Messages::OrderStatus::Rejected;
        }

        // Vwap guaranteed to be non-null by above check (Count > Min) with same arrival time
        const auto vwap = business_state.rolling_vwap.GetVwap(arrived_at_ns);
        assert(vwap.has_value());

        if (const bool created_alpha = TradeCreatedAlpha(strategy.band_bps, *vwap, trade); !created_alpha) {
            return Messages::OrderStatus::Rejected;
        }

        // Trade window total guaranteed to be non-null since it was just inserted (same timestamp)
        const auto total_traded_qty = business_state.trade_window.GetWindowTotal(arrived_at_ns);
        assert(total_traded_qty.has_value());

        const auto total_quote_qty = business_state.rolling_vwap.GetTotalQty(arrived_at_ns);
        assert(total_quote_qty.has_value());

        if (const bool under_participation_cap = total_traded_qty->qty * Strategy::CapScale <= strategy.participation_cap * total_quote_qty.value();
            !under_participation_cap)
        {
            return Messages::OrderStatus::Rejected;
        }

        // Max Quantity Check
        if (const bool under_max_qty = trade.qty <= strategy.max_quantity; !under_max_qty) {
            return Messages::OrderStatus::Rejected;
        }

        return Messages::OrderStatus::Accepted;
    }
}
