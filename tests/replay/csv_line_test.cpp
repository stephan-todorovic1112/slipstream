#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <array>
#include <string_view>

#include "slipstream/replay/csv_line.hpp"
#include "slipstream/replay/csv_parse_error.hpp"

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
