#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <array>
#include <string_view>

#include "slipstream/replay/csv_line.hpp"
#include "slipstream/replay/csv_parse_error.hpp"

// Split Line
TEST(CsvLineTest, SplitValidLineSucceedsOnValidQuote) {
    using namespace Slipstream;
    constexpr std::string_view valid_line = "09:30:00.003,Q,SYNTH3,87.37,55,87.49,50,,,";
    constexpr std::array<std::string_view, Replay::ExpectedCsvFields> expected_result
    {
        "09:30:00.003",
        "Q",
        "SYNTH3",
        "87.37",
        "55",
        "87.49",
        "50",
        "",
        "",
        "",
    };

    const auto result = Replay::SplitLine(valid_line);

    ASSERT_TRUE(result.has_value());
    EXPECT_THAT(result.value(), testing::ElementsAreArray(expected_result));
}

TEST(CsvLineTest, SplitValidLineSucceedsOnValidTrade) {
    using namespace Slipstream;
    constexpr std::string_view valid_line = "09:30:00.190,T,SYNTH2,,,,,248.53,65,B";
    constexpr std::array<std::string_view, Replay::ExpectedCsvFields> expected_result
    {
        "09:30:00.190",
        "T",
        "SYNTH2",
        "",
        "",
        "",
        "",
        "248.53",
        "65",
        "B",
    };

    const auto result = Replay::SplitLine(valid_line);

    ASSERT_TRUE(result.has_value());
    EXPECT_THAT(result.value(), testing::ElementsAreArray(expected_result));
}

TEST(CsvLineTest, SplitLineTooFewCommasFails) {
    using namespace Slipstream;

    // Deleted one comma
    constexpr std::string_view missing_comma_line = "09:30:00.190,T,SYNTH2,,,,248.53,65,B";

    const auto result = Replay::SplitLine(missing_comma_line);

    ASSERT_TRUE(!result.has_value());
    ASSERT_EQ(result.error(), Replay::CsvParseError::InvalidCommaCount);
}

TEST(CsvLineTest, SplitLineExtraCommasFails) {
    using namespace Slipstream;

    // Added one comma
    constexpr std::string_view extra_comma_line = "09:30:00.190,T,SYNTH2,,,,,,248.53,65,B";

    const auto result = Replay::SplitLine(extra_comma_line);

    ASSERT_TRUE(!result.has_value());
    ASSERT_EQ(result.error(), Replay::CsvParseError::InvalidCommaCount);
}

TEST(CsvLineTest, SplitLineEmptyFails) {
    using namespace Slipstream;

    // Added one comma
    constexpr std::string_view empty_line = "";

    const auto result = Replay::SplitLine(empty_line);

    ASSERT_TRUE(!result.has_value());
    ASSERT_EQ(result.error(), Replay::CsvParseError::InvalidCommaCount);
}

// Quotes

TEST(ParseQuoteTest, ValidQuoteMaxSymbolSizeSucceeds) {
    using namespace Slipstream;
    // Symbol Size 12 is max
    constexpr std::string_view valid_quote_line = "09:30:00.003,Q,SYNTH3456789,87.37,55,87.49,50,,,";
    constexpr Messages::QuoteBody expected_quote_body {
        .symbol = {'S', 'Y', 'N', 'T', 'H', '3', '4', '5', '6', '7', '8', '9'},
        .ts_ns = 34'200'003'000'000,
        .bid_qty = 55,
        .bid_px = 873700,
        .ask_qty = 50,
        .ask_px = 874900,
    };
    const auto split_line_result = Replay::SplitLine(valid_quote_line);

    ASSERT_TRUE(split_line_result.has_value());

    const auto result = Replay::ParseAsQuote(split_line_result.value());

    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(result.value(), expected_quote_body);
}

TEST(ParseQuoteTest, ValidQuoteValidSymbolSizeSucceeds) {
    using namespace Slipstream;
    // Symbol Size 12 is max
    constexpr std::string_view valid_quote_line = "09:30:00.003,Q,SYNTH3,87.37,55,87.49,50,,,";
    constexpr Messages::QuoteBody expected_quote_body {
        .symbol = {'S', 'Y', 'N', 'T', 'H', '3'},
        .ts_ns = 34'200'003'000'000,
        .bid_qty = 55,
        .bid_px = 873700,
        .ask_qty = 50,
        .ask_px = 874900,
    };
    const auto split_line_result = Replay::SplitLine(valid_quote_line);

    ASSERT_TRUE(split_line_result.has_value());

    const auto result = Replay::ParseAsQuote(split_line_result.value());

    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(result.value(), expected_quote_body);
}

struct ParseFailureData {
    std::string_view line;
    Slipstream::Replay::CsvParseError expected_error;
};

class ParseQuoteFailureTest : public testing::TestWithParam<ParseFailureData> {};

TEST_P(ParseQuoteFailureTest, ParseQuoteFailure) {
    using namespace Slipstream;

    auto [quote_line, expected_error] = GetParam();

    const auto split_line_result = Replay::SplitLine(quote_line);
    ASSERT_TRUE(split_line_result.has_value());

    const auto parse_quote_result = Replay::ParseAsQuote(split_line_result.value());
    ASSERT_FALSE(parse_quote_result.has_value());

    ASSERT_EQ(parse_quote_result.error(), expected_error);
}

INSTANTIATE_TEST_SUITE_P(ParseQuoteFailureCases, ParseQuoteFailureTest, testing::Values(
// Hours = 24
ParseFailureData{
    .line = "24:30:00.003,Q,SYNTH3,87.37,55,87.49,50,,,",
    .expected_error = Slipstream::Replay::CsvParseError::InvalidTimestampFormat
},
// Minutes = 60
ParseFailureData{
    .line = "09:60:00.003,Q,SYNTH3,87.37,55,87.49,50,,,",
    .expected_error = Slipstream::Replay::CsvParseError::InvalidTimestampFormat
},
// Seconds = 60
ParseFailureData{
    .line = "09:30:60.003,Q,SYNTH3,87.37,55,87.49,50,,,",
    .expected_error = Slipstream::Replay::CsvParseError::InvalidTimestampFormat
},
// 2 Fraction digits in ts
ParseFailureData{
    .line = "09:30:00.01,Q,SYNTH3,87.37,55,87.49,50,,,",
    .expected_error = Slipstream::Replay::CsvParseError::InvalidTimestampFormat
},
// 7 Fraction digits in ts
ParseFailureData{
    .line = "09:30:00.0000003,Q,SYNTH3,87.37,55,87.49,50,,,",
    .expected_error = Slipstream::Replay::CsvParseError::InvalidTimestampFormat
},
// Symbol too long
ParseFailureData{
    .line = "09:30:00.003,Q,SUPERLONGSYMB,87.37,55,87.49,50,,,",
    .expected_error = Slipstream::Replay::CsvParseError::InvalidSymbol
},
// Empty Symbol
ParseFailureData{
    .line = "09:30:00.003,Q,,87.37,55,87.49,50,,,",
    .expected_error = Slipstream::Replay::CsvParseError::InvalidSymbol
},
ParseFailureData{
    .line = "09:30:00.003,Q,SYNTH3,101.12345,55,87.49,50,,,",
    .expected_error = Slipstream::Replay::CsvParseError::QuoteInvalidBidPrice
},
ParseFailureData{
    .line = "09:30:00.003,Q,SYNTH3,87.37,55abc,87.49,50,,,",
    .expected_error = Slipstream::Replay::CsvParseError::QuoteInvalidBidQty
},
ParseFailureData{
    .line = "09:30:00.003,Q,SYNTH3,87.37,55,abc,50,,,",
    .expected_error = Slipstream::Replay::CsvParseError::QuoteInvalidAskPrice
},
ParseFailureData{
    .line = "09:30:00.003,Q,SYNTH3,87.37,55,87.49,99294967295,,,",
    .expected_error = Slipstream::Replay::CsvParseError::QuoteInvalidAskQty
}
));

// Trades

// Success " B / S / ? + trade_id

struct ParseTradeSuccessData{
    std::string_view trade_line;
    std::int64_t trade_id;
    Slipstream::Messages::TradeBody expected_body;
};

class ParseTradeSuccessTest : public ::testing::TestWithParam<ParseTradeSuccessData> {};

TEST_P(ParseTradeSuccessTest, ParseTradeSuccess) {
    using namespace Slipstream;

    auto [trade_line, trade_id, expected_body] = GetParam();

    const auto split_line_result = Replay::SplitLine(trade_line);
    ASSERT_TRUE(split_line_result.has_value());

    const auto parse_trade_result = Replay::ParseAsTrade(split_line_result.value(), trade_id);

    ASSERT_TRUE(parse_trade_result.has_value());
    ASSERT_EQ(parse_trade_result.value(), expected_body);
}

INSTANTIATE_TEST_SUITE_P(ParseTradeSuccessCases, ParseTradeSuccessTest, testing::Values(
ParseTradeSuccessData{
    .trade_line = "09:30:00.003,T,SYNTH3,,,,,248.53,65,B",
    .trade_id = 1,
    .expected_body = {
        .symbol = {'S','Y','N','T','H','3'},
        .ts_ns = 34'200'003'000'000,
        .qty = 65,
        .px = 2485300,
        .aggressor = Slipstream::Messages::Aggressor::Buyer,
        .trade_id = 1,
    },
},
ParseTradeSuccessData{
    .trade_line = "09:30:00.003,T,SYNTH3456789,,,,,248.53,65,B",
    .trade_id = 1,
    .expected_body = {
        .symbol = {'S','Y','N','T','H','3','4','5','6','7','8','9'},
        .ts_ns = 34'200'003'000'000,
        .qty = 65,
        .px = 2485300,
        .aggressor = Slipstream::Messages::Aggressor::Buyer,
        .trade_id = 1,
    },
},
ParseTradeSuccessData{
    .trade_line = "09:30:00.003,T,SYNTH3,,,,,248.53,65,S",
    .trade_id = 2,
    .expected_body = {
        .symbol = {'S','Y','N','T','H','3'},
        .ts_ns = 34'200'003'000'000,
        .qty = 65,
        .px = 2485300,
        .aggressor = Slipstream::Messages::Aggressor::Seller,
        .trade_id = 2,
    },
},
ParseTradeSuccessData{
    .trade_line = "09:30:00.003,T,SYNTH3,,,,,248.53,65,?",
    .trade_id = 3,
    .expected_body = {
        .symbol = {'S','Y','N','T','H','3'},
        .ts_ns = 34'200'003'000'000,
        .qty = 65,
        .px = 2485300,
        .aggressor = Slipstream::Messages::Aggressor::Unknown,
        .trade_id = 3,
    },
}
));

class ParseTradeFailureTest : public testing::TestWithParam<ParseFailureData> {};

TEST_P(ParseTradeFailureTest, ParseTradeFailure) {
    using namespace Slipstream;

    auto [trade_line, expected_error] = GetParam();

    const auto split_line_result = Replay::SplitLine(trade_line);
    ASSERT_TRUE(split_line_result.has_value());

    const auto parse_trade_result = Replay::ParseAsTrade(split_line_result.value(), 1);
    ASSERT_FALSE(parse_trade_result.has_value());

    ASSERT_EQ(parse_trade_result.error(), expected_error);
}

INSTANTIATE_TEST_SUITE_P(ParseTradeFailureCases, ParseTradeFailureTest, testing::Values(
// Hours = 24
ParseFailureData{
    .line = "24:30:00.003,T,SYNTH3,,,,,248.53,65,B",
    .expected_error = Slipstream::Replay::CsvParseError::InvalidTimestampFormat
},
// Minutes = 60
ParseFailureData{
    .line = "09:60:00.003,T,SYNTH3,,,,,248.53,65,B",
    .expected_error = Slipstream::Replay::CsvParseError::InvalidTimestampFormat
},
// Seconds = 60
ParseFailureData{
    .line = "09:30:60.003,T,SYNTH3,,,,,248.53,65,B",
    .expected_error = Slipstream::Replay::CsvParseError::InvalidTimestampFormat
},
// 2 Fraction digits in ts
ParseFailureData{
    .line = "09:30:00.01,T,SYNTH3,,,,,248.53,65,B",
    .expected_error = Slipstream::Replay::CsvParseError::InvalidTimestampFormat
},
// 7 Fraction digits in ts
ParseFailureData{
    .line = "09:30:00.0000003,T,SYNTH3,,,,,248.53,65,B",
    .expected_error = Slipstream::Replay::CsvParseError::InvalidTimestampFormat
},
// Symbol too long
ParseFailureData{
    .line = "09:30:00.003,T,SUPERLONGSYMB,,,,,248.53,65,B",
    .expected_error = Slipstream::Replay::CsvParseError::InvalidSymbol
},
// Empty Symbol
ParseFailureData{
    .line = "09:30:00.003,T,,,,,,248.53,65,B",
    .expected_error = Slipstream::Replay::CsvParseError::InvalidSymbol
},
// Invalid Price
ParseFailureData{
    .line = "09:30:00.003,T,SYNTH3,,,,,248.12345,65,B",
    .expected_error = Slipstream::Replay::CsvParseError::TradeInvalidPrice
},
// Invalid Qty
ParseFailureData{
    .line = "09:30:00.003,T,SYNTH3,,,,,248.53,55abc,B",
    .expected_error = Slipstream::Replay::CsvParseError::TradeInvalidQty
},
// Invalid Aggressor - Too many characters
ParseFailureData{
    .line = "09:30:00.003,T,SYNTH3,,,,,248.53,65,BS",
    .expected_error = Slipstream::Replay::CsvParseError::TradeInvalidAggressor
},
// Invalid Aggressor - Wrong Character
ParseFailureData{
    .line = "09:30:00.003,T,SYNTH3,,,,,248.53,65,X",
    .expected_error = Slipstream::Replay::CsvParseError::TradeInvalidAggressor
},
// Invalid Aggressor - Zero Characters (Empty)
ParseFailureData{
    .line = "09:30:00.003,T,SYNTH3,,,,,248.53,65,",
    .expected_error = Slipstream::Replay::CsvParseError::TradeInvalidAggressor
}
));
