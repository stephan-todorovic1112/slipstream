#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>

#include "slipstream/messages/gcmd.hpp"
#include "slipstream/server/decision_engine.hpp"
#include "slipstream/server/strategy.hpp"



namespace {

    constexpr std::int64_t DefaultWindowNs = 3'000'000'000;
    constexpr std::int64_t DefaultBufferCapacity = 1000;
    constexpr Slipstream::Server::Strategy DefaultStrategy{
        .symbol = "SYNTH1",
        .max_quantity = 500,
        .participation_cap = 30000,
        .vwap_window_ms = 1000,
        .band_bps = 5000
    };
    constexpr Slipstream::Messages::QuoteBody SampleQuote = {
        .symbol = "SYNTH1",
        .ts_ns = 1,
        .bid_qty = 1000,
        .bid_px = 1000000,
        .ask_qty = 1000,
        .ask_px = 1000000,
    };

    constexpr Slipstream::Messages::TradeBody valid_buy_trade{
        .symbol = "SYNTH1",
        .ts_ns = 2,
        .qty = 40,
        .px = 990000,
        .aggressor  = Slipstream::Messages::Aggressor::Buyer,
        .trade_id = 1,
    };

    constexpr Slipstream::Messages::TradeBody valid_sell_trade{
        .symbol = "SYNTH1",
        .ts_ns = 3,
        .qty = 40,
        .px = 1010000,
        .aggressor  = Slipstream::Messages::Aggressor::Seller,
        .trade_id = 1,
    };



    class DecisionEngineTest : public testing::Test {
    protected:
        Slipstream::Server::Strategy strategy{DefaultStrategy};
        Slipstream::Server::EngineState state{
            .rolling_vwap = Slipstream::Server::RollingVwap{DefaultBufferCapacity,DefaultWindowNs},
            .trade_window = Slipstream::Server::RollingWindow<Slipstream::Server::TradePayload>{DefaultBufferCapacity,DefaultWindowNs},
            .l1_book = Slipstream::Server::L1Book{},
            .window_ns = DefaultWindowNs,
            .has_full_window_elapsed =true,
            .is_first_quote = false,
        };
        std::int64_t now{0};

        void InsertIdenticalQuotes(const std::size_t num_quotes, const std::int64_t arrived_at) {
            for (std::size_t i{0UZ}; i < num_quotes; ++i) {
                ASSERT_TRUE(state.rolling_vwap.Insert(SampleQuote, arrived_at));
            }
        }

        void InsertTrade(const Slipstream::Server::TradePayload trade, const std::int64_t arrived_at) {
            ASSERT_TRUE(state.trade_window.Insert(trade,arrived_at));
        }
    };
}

// Baseline Test
TEST_F(DecisionEngineTest, BaselineAccepted) {
    using namespace Slipstream::Messages;
    using namespace Slipstream::Server;

    InsertIdenticalQuotes(10, 1);
    InsertTrade(TradePayload{valid_buy_trade.qty}, 2);

    const auto buy_decision = DecideOrderStatus(strategy, valid_buy_trade, state, 2);
    ASSERT_EQ(buy_decision, OrderStatus::Accepted);

    InsertTrade(TradePayload{valid_sell_trade.qty}, 3);
    const auto sell_decision = DecideOrderStatus(strategy, valid_sell_trade, state, 3);
    ASSERT_EQ(sell_decision, OrderStatus::Accepted);
}

// Warm-up Tests
TEST_F(DecisionEngineTest, WindowNotElapsedRejected) {
    using namespace Slipstream::Messages;
    using namespace Slipstream::Server;

    // Trading before Warmup -> Rejects
    state.has_full_window_elapsed = false;
    InsertIdenticalQuotes(10, 2);
    InsertTrade(TradePayload{valid_buy_trade.qty}, 3);

    const auto buy_decision = DecideOrderStatus(strategy, valid_buy_trade, state, 3);
    ASSERT_EQ(buy_decision, OrderStatus::Rejected);

}

TEST_F(DecisionEngineTest, TooFewQuotesRejected) {
    using namespace Slipstream::Messages;
    using namespace Slipstream::Server;

    // Trading before at least 10 quotes -> Rejected
    InsertIdenticalQuotes(9, 2);
    InsertTrade(TradePayload{valid_buy_trade.qty}, 3);

    const auto buy_decision = DecideOrderStatus(strategy, valid_buy_trade, state, 3);
    ASSERT_EQ(buy_decision, OrderStatus::Rejected);
}

TEST_F(DecisionEngineTest, QuotesExpiredRejected) {
    using namespace Slipstream::Messages;
    using namespace Slipstream::Server;

    // Trading after Quotes expire -> Rejected
    constexpr std::int64_t now_ns = 100000;
    InsertIdenticalQuotes(10, now_ns);

    const std::int64_t after_expiry = now_ns + state.window_ns + 1;

    InsertTrade(TradePayload{valid_buy_trade.qty}, after_expiry);
    const auto buy_decision = DecideOrderStatus(strategy, valid_buy_trade, state, after_expiry);
    ASSERT_EQ(buy_decision, OrderStatus::Rejected);
}

// Band Tests
TEST_F(DecisionEngineTest, BuyBelowVwapAccepted) {
    using namespace Slipstream::Messages;
    using namespace Slipstream::Server;

    InsertIdenticalQuotes(10, 1);

    TradeBody buy_trade = valid_buy_trade;
    buy_trade.px = 995000;

    InsertTrade(TradePayload{buy_trade.qty}, 2);
    const auto buy_decision = DecideOrderStatus(strategy, buy_trade, state, 2);
    ASSERT_EQ(buy_decision, OrderStatus::Accepted);
}

TEST_F(DecisionEngineTest, BuyAboveVwapRejected) {
    using namespace Slipstream::Messages;
    using namespace Slipstream::Server;

    InsertIdenticalQuotes(10, 1);

    TradeBody buy_trade = valid_buy_trade;
    buy_trade.px = 995001;

    InsertTrade(TradePayload{buy_trade.qty}, 2);
    const auto buy_decision = DecideOrderStatus(strategy, buy_trade, state, 2);
    ASSERT_EQ(buy_decision, OrderStatus::Rejected);
}

TEST_F(DecisionEngineTest, SellAboveVwapAccepted) {
    using namespace Slipstream::Messages;
    using namespace Slipstream::Server;

    InsertIdenticalQuotes(10, 1);

    TradeBody sell_trade = valid_sell_trade;
    sell_trade.px = 1005000;

    InsertTrade(TradePayload{sell_trade.qty}, 2);
    const auto buy_decision = DecideOrderStatus(strategy, sell_trade, state, 2);
    ASSERT_EQ(buy_decision, OrderStatus::Accepted);
}

TEST_F(DecisionEngineTest, SellBelowVwapRejected) {
    using namespace Slipstream::Messages;
    using namespace Slipstream::Server;

    InsertIdenticalQuotes(10, 1);

    TradeBody sell_trade = valid_sell_trade;
    sell_trade.px = 1004999;

    InsertTrade(TradePayload{sell_trade.qty}, 2);
    const auto buy_decision = DecideOrderStatus(strategy, sell_trade, state, 2);
    ASSERT_EQ(buy_decision, OrderStatus::Rejected);
}
// Participation Cap Tests

TEST_F(DecisionEngineTest, ExactParicipationCapAllowed) {
    using namespace Slipstream::Messages;
    using namespace Slipstream::Server;

    // 10 quotes x 2000 shares = 20,000 (cant exceed 600 total)
    InsertIdenticalQuotes(10, 1);

    // Earlier trade for 560 (40 left)
    ASSERT_TRUE(state.trade_window.Insert(TradePayload{.qty = 560}, 1));

    TradeBody buy_trade = valid_buy_trade;
    buy_trade.qty = 40;

    constexpr std::int64_t trade_arrived_at = 3;

    ASSERT_TRUE(state.trade_window.Insert(TradePayload{.qty = buy_trade.qty}, trade_arrived_at));

    // Exactly at cap -> Accepted
    const auto buy_decision = DecideOrderStatus(strategy, buy_trade,state, trade_arrived_at);
    ASSERT_EQ(buy_decision, OrderStatus::Accepted);
}

TEST_F(DecisionEngineTest, OverParicipationCapRejected) {
    using namespace Slipstream::Messages;
    using namespace Slipstream::Server;

    InsertIdenticalQuotes(10, 1);

    ASSERT_TRUE(state.trade_window.Insert(TradePayload{.qty = 561}, 1));

    TradeBody buy_trade = valid_buy_trade;
    buy_trade.qty = 40;

    constexpr std::int64_t trade_arrived_at = 3;

    ASSERT_TRUE(state.trade_window.Insert(TradePayload{.qty = buy_trade.qty}, trade_arrived_at));

    // Over cap by 1 -> Rejected
    const auto buy_decision = DecideOrderStatus(strategy, buy_trade,state, trade_arrived_at);
    ASSERT_EQ(buy_decision, OrderStatus::Rejected);
}

TEST_F(DecisionEngineTest, OldTradesOverCapRemovedFromWindow) {
    using namespace Slipstream::Messages;
    using namespace Slipstream::Server;

    constexpr std::int64_t arrived_at = 1;
    ASSERT_TRUE(state.trade_window.Insert(TradePayload{.qty = 561}, arrived_at));

    InsertIdenticalQuotes(10, arrived_at + (state.window_ns / 2));

    TradeBody buy_trade = valid_buy_trade;
    buy_trade.qty = 40;

    const std::int64_t later_arrival = arrived_at + state.window_ns + 1;

    ASSERT_TRUE(state.trade_window.Insert(TradePayload{.qty = buy_trade.qty}, later_arrival));

    const auto buy_decision = DecideOrderStatus(strategy, buy_trade,state, later_arrival);
    ASSERT_EQ(buy_decision, OrderStatus::Accepted);
}


// Max Quantity Tests

TEST_F(DecisionEngineTest, OverMaxQuantityRejected) {
    using namespace Slipstream::Messages;
    using namespace Slipstream::Server;

    constexpr std::int64_t arrived_at = 1;

    InsertIdenticalQuotes(10, arrived_at);

    // Max Qty = 500 (exceed by 1)
    TradeBody buy_trade = valid_buy_trade;
    buy_trade.qty = 501;
    constexpr std::int64_t trade_arrived_at = arrived_at + 1;

    ASSERT_TRUE(state.trade_window.Insert(TradePayload{.qty = buy_trade.qty}, trade_arrived_at));
    const auto buy_decision = DecideOrderStatus(strategy, buy_trade,state, trade_arrived_at);
    ASSERT_EQ(buy_decision, OrderStatus::Rejected);

}

TEST_F(DecisionEngineTest, ExactMaxQuantityAccepted) {
    using namespace Slipstream::Messages;
    using namespace Slipstream::Server;


    constexpr std::int64_t arrived_at = 1;

    InsertIdenticalQuotes(10, arrived_at);

    // Max Qty = 500 (exact match)
    TradeBody buy_trade = valid_buy_trade;
    buy_trade.qty = 500;
    constexpr std::int64_t trade_arrived_at = arrived_at + 1;

    ASSERT_TRUE(state.trade_window.Insert(TradePayload{.qty = buy_trade.qty}, trade_arrived_at));
    const auto buy_decision = DecideOrderStatus(strategy, buy_trade,state, trade_arrived_at);
    ASSERT_EQ(buy_decision, OrderStatus::Accepted);

}


