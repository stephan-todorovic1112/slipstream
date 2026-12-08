#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <string>

#include "slipstream/server/market_event.hpp"
#include "slipstream/server/l1_book.hpp"
#include "slipstream/server/rolling_vwap.hpp"
#include "slipstream/messages/gcmd.hpp"
#include "test_bodies.hpp"

namespace {

    std::int64_t GetCurrentTimeNs() {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
            ).count();
    }

    Slipstream::Messages::QuoteBody MakeSampleQuote() {
        Slipstream::Messages::QuoteBody quote{};
        quote.bid_qty = 55;
        quote.bid_px = 873700;
        quote.ask_qty = 50;
        quote.ask_px = 874900;
        return quote;
    }

    Slipstream::Messages::QuoteBody MakeSampleQuote2() {
        Slipstream::Messages::QuoteBody quote{};
        quote.bid_qty = 200;
        quote.bid_px = 2484800;
        quote.ask_qty = 150;
        quote.ask_px = 2485300;
        return quote;
    }

    Slipstream::Messages::QuoteBody MakeSampleQuote3() {
        Slipstream::Messages::QuoteBody quote{};
        quote.bid_qty = 900;
        quote.bid_px = 341800;
        quote.ask_qty = 1100;
        quote.ask_px = 341900;
        return quote;
    }

    Slipstream::Messages::QuoteBody MakeSampleQuote4() {
        Slipstream::Messages::QuoteBody quote{};
        quote.bid_qty = 300;
        quote.bid_px = 541800;
        quote.ask_qty = 1500;
        quote.ask_px = 541934;
        return quote;
    }

    constexpr std::int64_t ThreeSecondsNs = 30000000000;

    [[nodiscard]] std::int64_t CalcProduct(Slipstream::Messages::QuoteBody& quote) {
        return (quote.bid_qty * quote.bid_px) + (quote.ask_qty * quote.ask_px);
    }

    [[nodiscard]] std::int64_t CalcQty(Slipstream::Messages::QuoteBody& quote) {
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
TEST(RollingVwap, EmtpyVwapReturnsNull) {
    using namespace Slipstream::Server;

    constexpr std::int64_t window_ns = ThreeSecondsNs;

    RollingVwap rolling_vwap{3, window_ns};

    const std::int64_t now = std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()
        ).count();
    const auto result = rolling_vwap.GetVwap(now);

    ASSERT_FALSE(result.has_value());
}

TEST(RollingVwap, SingleQuoteCorrectVwap) {
    using namespace Slipstream::Server;
    using namespace Slipstream::Messages;
    constexpr std::int64_t window_ns = ThreeSecondsNs;

    RollingVwap rolling_vwap{3, window_ns};

    QuoteBody quote = MakeSampleQuote();

    const std::int64_t expected_vwap = ((quote.bid_qty * quote.bid_px) + (quote.ask_qty * quote.ask_px)) / (quote.bid_qty + quote.ask_qty);

    const std::int64_t arrived_at = GetCurrentTimeNs();

    auto insert_result = rolling_vwap.Insert(quote, arrived_at);
    ASSERT_TRUE(insert_result);

    const auto result = rolling_vwap.GetVwap(arrived_at);

    ASSERT_TRUE(result.has_value());

    ASSERT_EQ(result.value(), expected_vwap);
}

TEST(RollingVwap, AllQuotesExpiredReturnsNull) {
    using namespace Slipstream::Server;
    using namespace Slipstream::Messages;

    constexpr std::int64_t window_ns = ThreeSecondsNs;

    RollingVwap rolling_vwap{3, window_ns};

    QuoteBody quote1 = MakeSampleQuote();
    const std::int64_t q1_arrived_at = GetCurrentTimeNs();
    QuoteBody quote2 = MakeSampleQuote();
    const std::int64_t q2_arrived_at = GetCurrentTimeNs();
    QuoteBody quote3 = MakeSampleQuote();
    const std::int64_t q3_arrived_at = GetCurrentTimeNs();

    const auto insert_q1_result = rolling_vwap.Insert(quote1, q1_arrived_at);
    ASSERT_TRUE(insert_q1_result);

    const auto insert_q2_result = rolling_vwap.Insert(quote2, q2_arrived_at);
    ASSERT_TRUE(insert_q2_result);

    const auto insert_q3_result = rolling_vwap.Insert(quote3, q3_arrived_at);
    ASSERT_TRUE(insert_q3_result);

    const auto result = rolling_vwap.GetVwap(q3_arrived_at + window_ns + 1);

    // Everything evicted -> nullopt
    ASSERT_FALSE(result.has_value());
}

TEST(RollingVwap, QuoteOnBoundaryStaysIn) {
    using namespace Slipstream::Server;
    using namespace Slipstream::Messages;

    constexpr std::int64_t window_ns = ThreeSecondsNs;

    RollingVwap rolling_vwap{3, window_ns};

    QuoteBody quote = MakeSampleQuote();

    const std::int64_t expected_vwap = CalcProduct(quote) / CalcQty(quote);
    const std::int64_t arrived_at = GetCurrentTimeNs();

    const auto insert_result = rolling_vwap.Insert(quote, arrived_at);
    ASSERT_TRUE(insert_result);

    const auto result = rolling_vwap.GetVwap(arrived_at + window_ns);
    ASSERT_TRUE(result.has_value());

    ASSERT_EQ(result.value(), expected_vwap);

}

TEST(RollingVwap, SameTimestampsAllStay) {
    using namespace Slipstream::Server;
    using namespace Slipstream::Messages;

    constexpr std::int64_t window_ns = ThreeSecondsNs;

    RollingVwap rolling_vwap{3, window_ns};

    QuoteBody quote1 = MakeSampleQuote();
    QuoteBody quote2 = MakeSampleQuote2();
    QuoteBody quote3 = MakeSampleQuote3();

    std::int64_t expected_product{0};
    std::int64_t expected_qty{0};
    expected_product += CalcProduct(quote1);
    expected_qty += CalcQty(quote1);

    expected_product += CalcProduct(quote2);
    expected_qty += CalcQty(quote2);

    expected_product += CalcProduct(quote3);
    expected_qty += CalcQty(quote3);

    const std::int64_t expected_vwap = expected_product / expected_qty;

    const std::int64_t arrived_at = GetCurrentTimeNs();

    const auto insert_1_result = rolling_vwap.Insert(quote1, arrived_at);
    ASSERT_TRUE(insert_1_result);

    const auto insert_2_result = rolling_vwap.Insert(quote2, arrived_at);
    ASSERT_TRUE(insert_2_result);

    const auto insert_3_result = rolling_vwap.Insert(quote3, arrived_at);
    ASSERT_TRUE(insert_3_result);

    const auto result = rolling_vwap.GetVwap(arrived_at + window_ns);
    ASSERT_TRUE(result.has_value());

    ASSERT_EQ(result.value(), expected_vwap);

}

TEST(RollingVwap, WrapAroundEvictionWorks) {
    using namespace Slipstream::Server;
    using namespace Slipstream::Messages;

    constexpr std::int64_t window_ns = ThreeSecondsNs;

    RollingVwap rolling_vwap{3, window_ns};

    QuoteBody quote1 = MakeSampleQuote();
    QuoteBody quote2 = MakeSampleQuote2();
    QuoteBody quote3 = MakeSampleQuote3();
    QuoteBody quote4 = MakeSampleQuote4();

    const std::int64_t arrived_at = GetCurrentTimeNs();

    const auto result1 = rolling_vwap.Insert(quote1, arrived_at );
    ASSERT_TRUE(result1);

    const auto result2 = rolling_vwap.Insert(quote2, arrived_at + 1);
    ASSERT_TRUE(result2);

    const auto result3 = rolling_vwap.Insert(quote3, arrived_at + 2);
    ASSERT_TRUE(result3);

    const auto result4 = rolling_vwap.Insert(quote4, arrived_at + window_ns + 1);
    ASSERT_TRUE(result4);

    // Evict Quote 1
    std::int64_t expected_product = CalcProduct(quote2) + CalcProduct(quote3) + CalcProduct(quote4);
    std::int64_t expected_qty = CalcQty(quote2) + CalcQty(quote3) + CalcQty(quote4);

    std::int64_t expected_vwap = expected_product / expected_qty;

    // Get the result such that only the first one expired
    const auto vwap_result = rolling_vwap.GetVwap(arrived_at + window_ns + 1);

    ASSERT_TRUE(vwap_result.has_value());
    ASSERT_EQ(vwap_result.value(), expected_vwap);

    // Evict All but Quote 4
    std::int64_t expected_product_2 = CalcProduct(quote4);
    std::int64_t expected_qty_2 = CalcQty(quote4);

    std::int64_t expected_vwap_2 = expected_product_2 / expected_qty_2;
    const auto vwap_result_2 = rolling_vwap.GetVwap(arrived_at + 2 + window_ns + 1);

    ASSERT_TRUE(vwap_result_2.has_value());
    ASSERT_EQ(vwap_result_2.value(), expected_vwap_2);

}

TEST(RollingVwap, FullBufferReturnsFalse) {
    using namespace Slipstream::Server;
    using namespace Slipstream::Messages;

    constexpr std::int64_t window_ns = ThreeSecondsNs;

    RollingVwap rolling_vwap{3, window_ns};

    QuoteBody quote1 = MakeSampleQuote();
    QuoteBody quote2 = MakeSampleQuote2();
    QuoteBody quote3 = MakeSampleQuote3();
    QuoteBody quote4 = MakeSampleQuote4();

    const std::int64_t arrived_at = GetCurrentTimeNs();

    const auto result1 = rolling_vwap.Insert(quote1, arrived_at );
    ASSERT_TRUE(result1);

    const auto result2 = rolling_vwap.Insert(quote2, arrived_at + 1);
    ASSERT_TRUE(result2);

    const auto result3 = rolling_vwap.Insert(quote3, arrived_at + 2);
    ASSERT_TRUE(result3);

    // Insert within the window
    const auto result4 = rolling_vwap.Insert(quote4, arrived_at  + 4);
    ASSERT_FALSE(result4);

    // Evict Quote 1
    std::int64_t expected_product =  CalcProduct(quote1) + CalcProduct(quote2) + CalcProduct(quote3);
    std::int64_t expected_qty = CalcQty(quote1) + CalcQty(quote2) + CalcQty(quote3);
    std::int64_t expected_vwap = expected_product / expected_qty;

    // Vwap result should be first three
    const auto vwap_result = rolling_vwap.GetVwap(arrived_at + window_ns);

    ASSERT_TRUE(vwap_result.has_value());
    ASSERT_EQ(vwap_result.value(), expected_vwap);

}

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












