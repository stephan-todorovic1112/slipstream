#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <string>

#include "slipstream/server/market_event.hpp"
#include "slipstream/server/l1_book.hpp"
#include "slipstream/server/rolling_vwap.hpp"
#include "slipstream/server/rolling_window.hpp"
#include "slipstream/server/window_payloads.hpp"
#include "slipstream/messages/gcmd.hpp"
#include "test_bodies.hpp"

namespace {

    constexpr Slipstream::Server::QuotePayload ToPayload(const Slipstream::Messages::QuoteBody& quote) {
        return Slipstream::Server::QuotePayload{
            .product = (quote.bid_px * quote.bid_qty) + (quote.ask_px * quote.ask_qty),
            .qty = (quote.bid_qty + quote.ask_qty),
        };
    }

    constexpr Slipstream::Messages::QuoteBody MakeSampleQuote() {
        Slipstream::Messages::QuoteBody quote{};
        quote.bid_qty = 55;
        quote.bid_px = 873700;
        quote.ask_qty = 50;
        quote.ask_px = 874900;
        return quote;
    }

    constexpr Slipstream::Messages::QuoteBody MakeSampleQuote2() {
        Slipstream::Messages::QuoteBody quote{};
        quote.bid_qty = 200;
        quote.bid_px = 2484800;
        quote.ask_qty = 150;
        quote.ask_px = 2485300;
        return quote;
    }

    constexpr Slipstream::Messages::QuoteBody MakeSampleQuote3() {
        Slipstream::Messages::QuoteBody quote{};
        quote.bid_qty = 900;
        quote.bid_px = 341800;
        quote.ask_qty = 1100;
        quote.ask_px = 341900;
        return quote;
    }

    constexpr Slipstream::Messages::QuoteBody MakeSampleQuote4() {
        Slipstream::Messages::QuoteBody quote{};
        quote.bid_qty = 300;
        quote.bid_px = 541800;
        quote.ask_qty = 1500;
        quote.ask_px = 541934;
        return quote;
    }

    constexpr std::int64_t ThreeSecondsNs = 3'000'000'000;

    [[nodiscard]] constexpr std::int64_t CalcProduct(const Slipstream::Messages::QuoteBody& quote) {
        return (quote.bid_qty * quote.bid_px) + (quote.ask_qty * quote.ask_px);
    }

    [[nodiscard]] constexpr std::int64_t CalcQty(const Slipstream::Messages::QuoteBody& quote) {
        return (quote.bid_qty + quote.ask_qty);
    }


    [[nodiscard]] bool IsBookQuoteEqual(const Slipstream::Server::L1Data& l1_data,
        const Slipstream::Messages::QuoteBody& quote ) {

        return l1_data.bid_qty == quote.bid_qty &&
               l1_data.ask_qty == quote.ask_qty &&
               l1_data.bid_px == quote.bid_px &&
               l1_data.ask_px == quote.ask_px &&
               l1_data.ts_ns == quote.ts_ns;
    }
}

// L1 Book Tests

TEST(L1BookTests, InitialValueEmpty) {
    using namespace Slipstream::Server;

    L1Book l1_book{};

    const auto result = l1_book.Top();

    // Initial Value should be empty
    ASSERT_FALSE(result.has_value());
}

TEST(L1BookTests, ReturnsFirstValue) {
    using namespace Slipstream::Server;
    using namespace Slipstream::Messages;

    L1Book l1_book{};
    constexpr QuoteBody expected = TestBodies::SampleQuoteBody;

    l1_book.Update(expected);

    const auto result = l1_book.Top();
    ASSERT_TRUE(result.has_value());
    ASSERT_TRUE(IsBookQuoteEqual(result.value(), expected));

}

TEST(L1BookTests, ReturnsMostRecentValue) {
    using namespace Slipstream::Server;
    using namespace Slipstream::Messages;

    L1Book l1_book{};
    constexpr QuoteBody quote_1 = TestBodies::SampleQuoteBody;

    l1_book.Update(quote_1);

    // Change Relevant Fields for quote 2
    QuoteBody quote_2 = TestBodies::SampleQuoteBody;
    ++quote_2.bid_qty;
    ++quote_2.ask_qty;
    ++quote_2.bid_px;
    ++quote_2.ask_px;
    ++quote_2.ts_ns;

    l1_book.Update(quote_2);

    const auto result = l1_book.Top();
    ASSERT_TRUE(result.has_value());
    ASSERT_TRUE(IsBookQuoteEqual(result.value(), quote_2));
}

// RollingVwap Tests
TEST(RollingWindow, EmtpyWindowReturnsNull) {
    using namespace Slipstream::Server;

    constexpr std::int64_t window_ns = ThreeSecondsNs;

    RollingWindow<QuotePayload> rolling_window{3, window_ns};

    constexpr std::int64_t now{1};

    const auto result = rolling_window.GetWindowTotal(now);

    ASSERT_FALSE(result.has_value());

    constexpr std::size_t expected_count{0};
    const std::size_t window_count = rolling_window.Count(now);
    ASSERT_EQ(window_count,expected_count);

}

TEST(RollingWindow, SinglQuotePayloadCorrectTotal) {
    using namespace Slipstream::Server;
    using namespace Slipstream::Messages;
    constexpr std::int64_t window_ns = ThreeSecondsNs;

    RollingWindow<QuotePayload> rolling_window{3, window_ns};

    constexpr QuoteBody quote = MakeSampleQuote();

    constexpr QuotePayload expected_total{
        .product = 91798500,
        .qty = 105,
    };

    constexpr std::int64_t arrived_at{1};

    const auto insert_result = rolling_window.Insert(ToPayload(quote), arrived_at);
    ASSERT_TRUE(insert_result);

    const auto result = rolling_window.GetWindowTotal(arrived_at);

    ASSERT_TRUE(result.has_value());

    ASSERT_EQ(result.value(), expected_total);

    constexpr std::size_t expected_count{1};
    const std::size_t window_count = rolling_window.Count(arrived_at);
    ASSERT_EQ(window_count,expected_count);
}

TEST(RollingWindow, AllQuotePayloadsExpiredReturnsNull) {
    using namespace Slipstream::Server;
    using namespace Slipstream::Messages;

    constexpr std::int64_t window_ns = ThreeSecondsNs;
    RollingWindow<QuotePayload> rolling_window{3, window_ns};

    constexpr QuoteBody quote1 = MakeSampleQuote();
    constexpr std::int64_t q1_arrived_at{1};

    constexpr QuoteBody quote2 = MakeSampleQuote();
    constexpr std::int64_t q2_arrived_at{2};

    constexpr QuoteBody quote3 = MakeSampleQuote();
    constexpr std::int64_t q3_arrived_at{3};

    const auto insert_q1_result = rolling_window.Insert(ToPayload(quote1), q1_arrived_at);
    ASSERT_TRUE(insert_q1_result);

    const auto insert_q2_result = rolling_window.Insert(ToPayload(quote2), q2_arrived_at);
    ASSERT_TRUE(insert_q2_result);

    const auto insert_q3_result = rolling_window.Insert(ToPayload(quote3), q3_arrived_at);
    ASSERT_TRUE(insert_q3_result);

    const auto result = rolling_window.GetWindowTotal(q3_arrived_at + window_ns + 1);

    // Everything evicted -> nullopt
    ASSERT_FALSE(result.has_value());

    constexpr std::size_t expected_count{0};
    const std::size_t window_count = rolling_window.Count(q3_arrived_at + window_ns + 1);
    ASSERT_EQ(window_count,expected_count);
}

TEST(RollingWindow, QuotePayloadOnBoundaryStaysIn) {
    using namespace Slipstream::Server;
    using namespace Slipstream::Messages;

    constexpr std::int64_t window_ns = ThreeSecondsNs;
    RollingWindow<QuotePayload> rolling_window{3, window_ns};

    constexpr QuoteBody quote = MakeSampleQuote();

    constexpr QuotePayload expected_total{
        .product = 91798500,
        .qty = 105,
    };

    constexpr std::int64_t arrived_at{1};

    const auto insert_result = rolling_window.Insert(ToPayload(quote), arrived_at);
    ASSERT_TRUE(insert_result);

    const auto result = rolling_window.GetWindowTotal(arrived_at + window_ns);
    ASSERT_TRUE(result.has_value());

    ASSERT_EQ(result.value(), expected_total);

    constexpr std::size_t expected_count{1};
    const std::size_t window_count = rolling_window.Count(arrived_at + window_ns);
    ASSERT_EQ(window_count,expected_count);

}

TEST(RollingWindow, SameTimestampsAllStay) {
    using namespace Slipstream::Server;
    using namespace Slipstream::Messages;

    constexpr std::int64_t window_ns = ThreeSecondsNs;

    RollingWindow<QuotePayload> rolling_window{3, window_ns};

    constexpr QuoteBody quote1 = MakeSampleQuote();
    constexpr QuoteBody quote2 = MakeSampleQuote2();
    constexpr QuoteBody quote3 = MakeSampleQuote3();

    constexpr QuotePayload expected_total{
        .product = 1645263500,
        .qty = 2455,
    };

    constexpr std::int64_t arrived_at{1};

    const auto insert_1_result = rolling_window.Insert(ToPayload(quote1), arrived_at);
    ASSERT_TRUE(insert_1_result);

    const auto insert_2_result = rolling_window.Insert(ToPayload(quote2), arrived_at);
    ASSERT_TRUE(insert_2_result);

    const auto insert_3_result = rolling_window.Insert(ToPayload(quote3), arrived_at);
    ASSERT_TRUE(insert_3_result);

    const auto result = rolling_window.GetWindowTotal(arrived_at + window_ns);
    ASSERT_TRUE(result.has_value());

    ASSERT_EQ(result.value(), expected_total);

    constexpr std::size_t expected_count{3};
    const std::size_t window_count = rolling_window.Count(arrived_at + window_ns);
    ASSERT_EQ(window_count,expected_count);

}

TEST(RollingWindow, WrapAroundEvictionWorks) {
    using namespace Slipstream::Server;
    using namespace Slipstream::Messages;

    constexpr std::int64_t window_ns = ThreeSecondsNs;

    RollingWindow<QuotePayload> rolling_window{3, window_ns};

    constexpr QuoteBody quote1 = MakeSampleQuote();
    constexpr QuoteBody quote2 = MakeSampleQuote2();
    constexpr QuoteBody quote3 = MakeSampleQuote3();
    constexpr QuoteBody quote4 = MakeSampleQuote4();

    constexpr std::int64_t arrived_at{1};

    const auto result1 = rolling_window.Insert(ToPayload(quote1), arrived_at );
    ASSERT_TRUE(result1);

    const auto result2 = rolling_window.Insert(ToPayload(quote2), arrived_at + 1);
    ASSERT_TRUE(result2);

    const auto result3 = rolling_window.Insert(ToPayload(quote3), arrived_at + 2);
    ASSERT_TRUE(result3);

    const auto result4 = rolling_window.Insert(ToPayload(quote4), arrived_at + window_ns + 1);
    ASSERT_TRUE(result4);

    // Evict Quote 1
    constexpr QuotePayload expected_total_1{
        .product = 2528906000,
        .qty = 4150,
    };

    // Get the result such that only the first one expired
    const auto window_total = rolling_window.GetWindowTotal(arrived_at + window_ns + 1);

    ASSERT_TRUE(window_total.has_value());
    ASSERT_EQ(window_total.value(), expected_total_1);

    constexpr std::size_t expected_count_1{3};
    const std::size_t window_count_1 = rolling_window.Count(arrived_at + window_ns + 1);
    ASSERT_EQ(window_count_1,expected_count_1);

    // Evict All but Quote 4
    constexpr QuotePayload expected_total_2{
        .product = 975441000,
        .qty = 1800,
    };

    const auto window_total_2 = rolling_window.GetWindowTotal(arrived_at + 2 + window_ns + 1);

    ASSERT_TRUE(window_total_2.has_value());
    ASSERT_EQ(window_total_2.value(), expected_total_2);

    constexpr std::size_t expected_count_2{1};
    const std::size_t window_count_2 = rolling_window.Count(arrived_at + 2 + window_ns + 1);
    ASSERT_EQ(window_count_2,expected_count_2);

}

TEST(RollingWindow, FullBufferReturnsFalse) {
    using namespace Slipstream::Server;
    using namespace Slipstream::Messages;

    constexpr std::int64_t window_ns = ThreeSecondsNs;

    RollingWindow<QuotePayload> rolling_window{3, window_ns};

    constexpr QuoteBody quote1 = MakeSampleQuote();
    constexpr QuoteBody quote2 = MakeSampleQuote2();
    constexpr QuoteBody quote3 = MakeSampleQuote3();
    constexpr QuoteBody quote4 = MakeSampleQuote4();

    constexpr std::int64_t arrived_at{1};

    const auto result1 = rolling_window.Insert(ToPayload(quote1), arrived_at );
    ASSERT_TRUE(result1);

    const auto result2 = rolling_window.Insert(ToPayload(quote2), arrived_at + 1);
    ASSERT_TRUE(result2);

    const auto result3 = rolling_window.Insert(ToPayload(quote3), arrived_at + 2);
    ASSERT_TRUE(result3);

    // Insert within the window
    const auto result4 = rolling_window.Insert(ToPayload(quote4), arrived_at + 4);
    ASSERT_FALSE(result4);

    // Evict Quote 1
    constexpr QuotePayload expected_total_2{
        .product = 1645263500,
        .qty = 2455,
    };

    // Vwap result should be first three
    const auto window_total = rolling_window.GetWindowTotal(arrived_at + window_ns);

    ASSERT_TRUE(window_total.has_value());
    ASSERT_EQ(window_total.value(), expected_total_2);

    constexpr std::size_t expected_count{3};
    const std::size_t window_count = rolling_window.Count(arrived_at + window_ns);
    ASSERT_EQ(window_count,expected_count);

}

// Symbol Tests
TEST(SymbolTests, SameSymbolMarketDataMatches) {
    using namespace Slipstream::Server;
    using namespace Slipstream::Messages;

    const std::string expected = "SYNTH1";

    QuoteBody quote{};
    std::memcpy(&quote.symbol, expected.c_str(), expected.size());

    TradeBody trade{};
    std::memcpy(&trade.symbol, expected.c_str(), expected.size());

    MarketData quote_data { quote};
    MarketData trade_data { trade};

    const auto quote_match = IsSymbolMatch(quote_data, expected);
    ASSERT_TRUE(quote_match);

    const auto trade_match = IsSymbolMatch(trade_data, expected);
    ASSERT_TRUE(trade_match);
}

TEST(SymbolTests, MismatchedSymbolsRejected) {
    using namespace Slipstream::Server;
    using namespace Slipstream::Messages;

    const std::string expected = "SYNTH1";

    const std::string different_number = "SYNTH2";
    const std::string missing_number = "SYNTH";
    const std::string too_long = "SYNTH10";

    std::array mismatches{different_number,missing_number, too_long};

    QuoteBody quote{};
    std::memcpy(&quote.symbol, expected.c_str(), expected.size());

    TradeBody trade{};
    std::memcpy(&trade.symbol, expected.c_str(), expected.size());

    MarketData quote_data { quote};
    MarketData trade_data { trade};

    for (const auto& mismatch : mismatches) {
        const auto is_quote_match = IsSymbolMatch(quote_data, mismatch);
        const auto trade_match = IsSymbolMatch(trade_data, mismatch);
        ASSERT_FALSE(is_quote_match);
        ASSERT_FALSE(trade_match);
    }
}

TEST(SymbolTests, HandlesFullWidthNonTerminatedCorrectly) {
    using namespace Slipstream::Server;
    using namespace Slipstream::Messages;

    // Size 12 no null terminator
    const std::string expected = "ABCDEFGHIJKL";

    const std::string max_length_invalid = "AAAAAAAAAAAA";

    QuoteBody quote{};
    std::memcpy(&quote.symbol, expected.c_str(), expected.size());

    TradeBody trade{};
    std::memcpy(&trade.symbol, expected.c_str(), expected.size());

    const auto quote_match = IsSymbolMatch(quote, expected);
    ASSERT_TRUE(quote_match);
    const auto trade_match = IsSymbolMatch(trade, expected);
    ASSERT_TRUE(trade_match);

    const auto quote_match_2 = IsSymbolMatch(quote, max_length_invalid);
    ASSERT_FALSE(quote_match_2);
    const auto trade_match_2 = IsSymbolMatch(trade, max_length_invalid);
    ASSERT_FALSE(trade_match_2);

}












