#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <string>

#include "slipstream/server/execution_report.hpp"

namespace {
    struct FormatFixedPointTestCase {
        std::int64_t value;
        std::size_t decimal_places;
        std::string expected;
    };

    class ExecutionReportFixedPointTest : public testing::TestWithParam<FormatFixedPointTestCase> {};

    struct DivideRoundHalfAwayData {
        std::int64_t num;
        std::int64_t den;
        std::int64_t expected;
    };

    class ExecutionReportDivideRoundHalfAwayTest : public testing::TestWithParam<DivideRoundHalfAwayData> {};
}

TEST_P(ExecutionReportFixedPointTest, FormatFixedPointParsesCorrectly) {
    using namespace Slipstream::Server;

    const FormatFixedPointTestCase data = GetParam();
    const auto result = FormatFixedPoint(data.value, data.decimal_places);

    ASSERT_EQ(result, data.expected);
}

INSTANTIATE_TEST_SUITE_P(AllValidStringsParseCorrectly, ExecutionReportFixedPointTest, testing::Values(
FormatFixedPointTestCase{
    .value = 1012438,
    .decimal_places = 4,
    .expected = "101.2438"
},
FormatFixedPointTestCase{
    .value = 1010500,
    .decimal_places = 4,
    .expected = "101.0500"
},
FormatFixedPointTestCase{
    .value = -260,
    .decimal_places = 2,
    .expected = "-2.60"
},
FormatFixedPointTestCase{
    .value = 5,
    .decimal_places = 2,
    .expected = "0.05"
},
FormatFixedPointTestCase{
    .value = -5,
    .decimal_places = 2,
    .expected = "-0.05"
},
FormatFixedPointTestCase{
    .value = 0,
    .decimal_places = 2,
    .expected = "0.00"
}
));

TEST_P(ExecutionReportDivideRoundHalfAwayTest, DivideRoundHalfAwayIsCorrect) {
    using namespace Slipstream::Server;

    const DivideRoundHalfAwayData data = GetParam();
    const auto result = DivideRoundHalfAway(data.num, data.den);

    ASSERT_EQ(result, data.expected);
}

INSTANTIATE_TEST_SUITE_P(DivideRoundHalfAwayTest, ExecutionReportDivideRoundHalfAwayTest, testing::Values(
// Exact Half
DivideRoundHalfAwayData {
    .num = 7,
    .den = 2,
    .expected = 4
},
DivideRoundHalfAwayData {
    .num = -7,
    .den = 2,
    .expected = -4
},
DivideRoundHalfAwayData {
    .num = 7,
    .den = -2,
    .expected = -4
},
DivideRoundHalfAwayData {
    .num = -7,
    .den = -2,
    .expected = 4
},
// Below Half -> Rounds toward Zero
DivideRoundHalfAwayData {
    .num = 4,
    .den = 3,
    .expected = 1
},
DivideRoundHalfAwayData {
    .num = -4,
    .den = 3,
    .expected = -1
},
// Above Half -> Rounds away
DivideRoundHalfAwayData {
    .num = 5,
    .den = 3,
    .expected = 2
},
DivideRoundHalfAwayData {
    .num = -5,
    .den = 3,
    .expected = -2
},
// Exact Division
DivideRoundHalfAwayData {
    .num = 6,
    .den = 3,
    .expected = 2
},
// Zero
DivideRoundHalfAwayData {
    .num = 0,
    .den = 5,
    .expected = 0
},
// Slippage Case
DivideRoundHalfAwayData {
    .num = -263'000'000,
    .den = 1'012'701,
    .expected = -260
}
));
