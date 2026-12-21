#pragma once

#include <cstddef>
#include <cstdint>

#include "slipstream/messages/gcoe.hpp"
#include "slipstream/messages/gcmd.hpp"

#include "slipstream/server/window_payloads.hpp"
#include "slipstream/server/rolling_window.hpp"
#include "slipstream/server/rolling_vwap.hpp"
#include "slipstream/server/l1_book.hpp"
#include "slipstream/server/strategy.hpp"

namespace Slipstream::Server {

    inline constexpr std::size_t MinimumValidVwapWindowSize = 10;

    struct EngineState {
        RollingVwap rolling_vwap;
        RollingWindow<TradePayload> trade_window;
        L1Book l1_book;
        const std::int64_t window_ns;
        std::uint64_t client_order_id_counter{0};
        std::int64_t first_quote_arrived_at_ns{0};
        bool has_full_window_elapsed{false};
        bool is_first_quote{true};
        Messages::SessionState session_state{Messages::SessionState::Open};
    };


    [[nodiscard]] bool TradeCreatedAlpha(
        std::int64_t band_bps,
        std::int64_t vwap,
        const Messages::TradeBody& trade);

    [[nodiscard]] Messages::OrderStatus DecideOrderStatus(
            const Strategy& strategy,
            const Messages::TradeBody& trade,
            EngineState& business_state,
            std::int64_t arrived_at_ns
            );
}
