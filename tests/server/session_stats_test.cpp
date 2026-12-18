#include <gtest/gtest.h>

#include <cstdint>
#include <limits>

#include "slipstream/messages/gcoe.hpp"
#include "slipstream/server/session_stats.hpp"

namespace {

    constexpr Slipstream::Messages::NewOrderBody SampleBuyOrder {
        .client_order_id = 1,
        .symbol = {'S','Y','N','T','H','1'},
        .status = Slipstream::Messages::OrderStatus::Accepted,
        .ts_ns = 1,
        .trade_id = 1,
        .side = Slipstream::Messages::Side::Buy,
        .qty = 500,
        .limit_px = 2364000,
    };

    constexpr Slipstream::Messages::NewOrderBody SampleSellOrder {
        .client_order_id = 2,
        .symbol = {'S','Y','N','T','H','1'},
        .status = Slipstream::Messages::OrderStatus::Accepted,
        .ts_ns = 2,
        .trade_id = 2,
        .side = Slipstream::Messages::Side::Sell,
        .qty = 255,
        .limit_px = 8246000,
    };
}

// Per Side Routing
TEST(SessionStats, SideRoutesCorrectly) {
    using namespace Slipstream::Server;

    SessionStats expected_session_stats {};
    SessionStats session_stats{};

    // Buy Trade Accepted
    constexpr auto buy_trade_accepted{SampleBuyOrder};

    expected_session_stats.buy_notional += buy_trade_accepted.qty * buy_trade_accepted.limit_px;
    expected_session_stats.buy_qty += buy_trade_accepted.qty;
    expected_session_stats.accepted_count += 1;

    const bool update_buy_accepted_result = UpdateTradeStats(session_stats, buy_trade_accepted);
    ASSERT_TRUE(update_buy_accepted_result);

    ASSERT_EQ(session_stats, expected_session_stats);

    // Sell Trade Accepted
    constexpr auto sell_trade_accepted{SampleSellOrder};

    expected_session_stats.sell_notional += sell_trade_accepted.qty * sell_trade_accepted.limit_px;
    expected_session_stats.sell_qty += sell_trade_accepted.qty;
    expected_session_stats.accepted_count += 1;

    const bool update_sell_accepted_result = UpdateTradeStats(session_stats, sell_trade_accepted);
    ASSERT_TRUE(update_sell_accepted_result);

    ASSERT_EQ(session_stats, expected_session_stats);

    // Buy Trade Rejected
    auto buy_trade_rejected{SampleBuyOrder};
    buy_trade_rejected.status = Slipstream::Messages::OrderStatus::Rejected;

    expected_session_stats.buy_notional += buy_trade_rejected.qty * buy_trade_rejected.limit_px;
    expected_session_stats.buy_qty += buy_trade_rejected.qty;
    expected_session_stats.rejected_count += 1;

    const bool update_buy_rejected_result = UpdateTradeStats(session_stats, buy_trade_rejected);
    ASSERT_TRUE(update_buy_rejected_result);

    ASSERT_EQ(session_stats, expected_session_stats);

    // Sell Trade Accepted
    auto sell_trade_rejected{SampleSellOrder};
    sell_trade_rejected.status = Slipstream::Messages::OrderStatus::Rejected;

    expected_session_stats.sell_notional += sell_trade_rejected.qty * sell_trade_rejected.limit_px;
    expected_session_stats.sell_qty += sell_trade_rejected.qty;
    expected_session_stats.rejected_count += 1;

    const bool update_sell_rejected_result = UpdateTradeStats(session_stats, sell_trade_rejected);
    ASSERT_TRUE(update_sell_rejected_result);

    ASSERT_EQ(session_stats, expected_session_stats);

}

TEST(SessionStats, UnknownAggressorOnlyIncrementsUnknownCount) {
    using namespace Slipstream::Server;

    SessionStats expected_session_stats{};
    SessionStats session_stats{};

    // An Invalid Aggressor (?) will call HandleUnknownAggressor
    HandleUnknownAggressor(session_stats);
    expected_session_stats.unknown_side_count += 1;

    ASSERT_EQ(session_stats, expected_session_stats);

}


TEST(SessionStats, CheckedAddAtBoundary) {
    using namespace Slipstream::Server;

    SessionStats session_stats{};

    const std::int64_t buy_notional_before = session_stats.buy_notional;

    const std::int64_t maximum_headroom = std::numeric_limits<std::int64_t>::max() - session_stats.buy_notional;

    const bool add_max_result = CheckedAdd(session_stats, &SessionStats::buy_notional, maximum_headroom);
    ASSERT_TRUE(add_max_result);

    ASSERT_EQ(session_stats.buy_notional,buy_notional_before + maximum_headroom);

    const bool add_one_to_max_result = CheckedAdd(session_stats, &SessionStats::buy_notional, 1);
    ASSERT_FALSE(add_one_to_max_result);

    // Check that buy notional didnt change
    ASSERT_EQ(session_stats.buy_notional,buy_notional_before + maximum_headroom);
}

TEST(SessionStats, FailedTradeAddLeavesStatsUnchanged) {
    using namespace Slipstream::Server;

    SessionStats expected_session_stats{
        .buy_notional = std::numeric_limits<std::int64_t>::max() - 3,
        .buy_qty = 5'000,
        .accepted_count = 100,
        .rejected_count = 100,
        .unknown_side_count = 100,
    };

    SessionStats session_stats{expected_session_stats};

    constexpr auto buy_order{SampleBuyOrder};

    const bool buy_order_result = UpdateTradeStats(session_stats, buy_order);
    ASSERT_FALSE(buy_order_result);

    ASSERT_EQ(session_stats, expected_session_stats);

}

TEST(SessionStats, FailedQuoteAddLeavesStatsUnchanged) {
    using namespace Slipstream::Server;

    SessionStats expected_session_stats{
        .market_qty = 5'000,
        .quote_notional = std::numeric_limits<std::int64_t>::max() - 3,
        .accepted_count = 100,
        .rejected_count = 100,
        .unknown_side_count = 100,
    };

    SessionStats session_stats{expected_session_stats};

    constexpr Slipstream::Messages::QuoteBody quote{
        .symbol = {'S','Y','N','T','H','1'},
        .ts_ns = 1,
        .bid_qty = 100,
        .bid_px = 10000,
        .ask_qty = 100,
        .ask_px = 1000,
    };

    const bool quote_result = UpdateQuoteStats(session_stats, quote);
    ASSERT_FALSE(quote_result);

    ASSERT_EQ(session_stats, expected_session_stats);

}
