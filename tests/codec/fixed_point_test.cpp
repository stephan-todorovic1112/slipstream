
#include <gtest/gtest.h>

#include <cstdint>
#include <expected>
#include <limits>
#include <string>
#include <string_view>

#include "slipstream/codec/fixed_point.hpp"

using Slipstream::Codec::FixedPointParseError;

// Success Tests

namespace {
    constexpr std::size_t LargestLeftPrice =
        Slipstream::Codec::Constants::CalcLargestLeft(Slipstream::Codec::Constants::PriceDecimalPlaces);

}

struct FixedPointAcceptData {
    std::string csv_format;
    std::int64_t expected_fixed_point;
};

class FixedPointSuccessTest : public testing::TestWithParam<FixedPointAcceptData>{};

TEST_P(FixedPointSuccessTest, ParseFixedPointSuccess) {
    auto [csv_format, expected_fixed_point] = GetParam();

    const auto result = Slipstream::Codec::ParseFixedPoint(csv_format);

    // No error
    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(result.value(), expected_fixed_point);
}

INSTANTIATE_TEST_SUITE_P(FixedPointSuccessCases, FixedPointSuccessTest, testing::Values(
    FixedPointAcceptData{.csv_format= "101.25", .expected_fixed_point = 1012500},
    FixedPointAcceptData{.csv_format= "1249.95", .expected_fixed_point = 12499500},
    FixedPointAcceptData{.csv_format= "34.20", .expected_fixed_point = 342000},
    FixedPointAcceptData{.csv_format= "101", .expected_fixed_point = 1010000},
    FixedPointAcceptData{.csv_format= "101.5", .expected_fixed_point = 1015000},
    FixedPointAcceptData{.csv_format= "101.250", .expected_fixed_point = 1012500},
    FixedPointAcceptData{.csv_format= "101.2500", .expected_fixed_point = 1012500},
    FixedPointAcceptData{.csv_format= "101.05", .expected_fixed_point = 1010500},
    FixedPointAcceptData{.csv_format= "101.001", .expected_fixed_point = 1010010},
    FixedPointAcceptData{.csv_format= "0.001", .expected_fixed_point = 10},
    FixedPointAcceptData{.csv_format= "0.0001", .expected_fixed_point = 1},
    FixedPointAcceptData{.csv_format= "0", .expected_fixed_point = 0},
    FixedPointAcceptData{.csv_format= "0.00", .expected_fixed_point = 0},
    FixedPointAcceptData{
        .csv_format= std::to_string(LargestLeftPrice) + ".9999",
        .expected_fixed_point = 9223372036854769999
    },
    FixedPointAcceptData{
        .csv_format= std::to_string(LargestLeftPrice),
        .expected_fixed_point = 9223372036854760000
        }
        ));

// Error Test

struct FixedPointRejectData {
    std::string csv_format;
    FixedPointParseError expected_error;
};

class FixedPointFailureTest : public testing::TestWithParam<FixedPointRejectData>{};

TEST_P(FixedPointFailureTest, ParseFixedPointFailure) {
    auto [csv_format, expected_error] = GetParam();

    const auto result = Slipstream::Codec::ParseFixedPoint(csv_format);

    ASSERT_FALSE(result.has_value());
    ASSERT_EQ(result.error(), expected_error);
}

INSTANTIATE_TEST_SUITE_P(FixedPointFailureCases, FixedPointFailureTest, testing::Values(
    FixedPointRejectData{.csv_format= "101.12345", .expected_error = FixedPointParseError::TooManyDecimalValues},
    FixedPointRejectData{.csv_format= "", .expected_error = FixedPointParseError::InvalidInput},
    FixedPointRejectData{.csv_format= ".", .expected_error = FixedPointParseError::InvalidInput},
    FixedPointRejectData{.csv_format= "101.", .expected_error = FixedPointParseError::InvalidInput},
    FixedPointRejectData{.csv_format= ".25", .expected_error = FixedPointParseError::InvalidInput},
    FixedPointRejectData{.csv_format= "10x.25", .expected_error = FixedPointParseError::InvalidInput},
    FixedPointRejectData{.csv_format= "abc", .expected_error = FixedPointParseError::InvalidInput},
    FixedPointRejectData{.csv_format= "1.2.3", .expected_error = FixedPointParseError::InvalidInput},
    FixedPointRejectData{.csv_format= " 101.25", .expected_error = FixedPointParseError::InvalidInput},
    FixedPointRejectData{.csv_format= "101.25 ", .expected_error = FixedPointParseError::InvalidInput},
    FixedPointRejectData{.csv_format= "-101.25", .expected_error = FixedPointParseError::InvalidInput},
    FixedPointRejectData{.csv_format= "+101.25", .expected_error = FixedPointParseError::InvalidInput},
    FixedPointRejectData{
        .csv_format= std::to_string(LargestLeftPrice + 1) + ".9999",
        .expected_error = FixedPointParseError::InvalidInput
    },
    FixedPointRejectData{
        .csv_format= std::to_string(LargestLeftPrice + 1),
        .expected_error = FixedPointParseError::InvalidInput
    },
    FixedPointRejectData{
        .csv_format= std::to_string(std::numeric_limits<std::int64_t>::max()) + "1",
        .expected_error = FixedPointParseError::InvalidInput
    }
    ));


// DecimalPlaces = 2 (for --band-bps CLI arg)
class FixedPoint2DpSuccessTest : public testing::TestWithParam<FixedPointAcceptData>{};
class FixedPoint2DpFailureTest : public testing::TestWithParam<FixedPointRejectData>{};

TEST_P(FixedPoint2DpSuccessTest, Parse2DpFixedPointSuccess) {
    auto [csv_format, expected_fixed_point] = GetParam();

    const auto result = Slipstream::Codec::ParseFixedPoint<2>(csv_format);

    // No error
    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(result.value(), expected_fixed_point);
}

INSTANTIATE_TEST_SUITE_P(Parse2DPFixedPointSuccess, FixedPoint2DpSuccessTest, testing::Values(
    FixedPointAcceptData{.csv_format= "25.5", .expected_fixed_point = 2550},
    FixedPointAcceptData{.csv_format= "0.01", .expected_fixed_point = 1}
        ));

TEST_P(FixedPoint2DpFailureTest, Parse2DpFixedPointFailure) {
    auto [csv_format, expected_error] = GetParam();

    const auto result = Slipstream::Codec::ParseFixedPoint<2>(csv_format);

    ASSERT_FALSE(result.has_value());
    ASSERT_EQ(result.error(), expected_error);
}

INSTANTIATE_TEST_SUITE_P(Parse2DpFixedPointFailure, FixedPoint2DpFailureTest, testing::Values(
    FixedPointRejectData{.csv_format= "25.555", .expected_error = FixedPointParseError::TooManyDecimalValues}
    ));


// DecimalPlaces = 6 (for --participation-cap CLI arg)
class FixedPoint6DpSuccessTest : public testing::TestWithParam<FixedPointAcceptData>{};
class FixedPoint6DpFailureTest : public testing::TestWithParam<FixedPointRejectData>{};

TEST_P(FixedPoint6DpSuccessTest, Parse6DpFixedPointSuccess) {
    auto [csv_format, expected_fixed_point] = GetParam();

    const auto result = Slipstream::Codec::ParseFixedPoint<6>(csv_format);

    // No error
    ASSERT_TRUE(result.has_value());
    ASSERT_EQ(result.value(), expected_fixed_point);
}

INSTANTIATE_TEST_SUITE_P(Parse6DPFixedPointSuccess, FixedPoint6DpSuccessTest, testing::Values(
    FixedPointAcceptData{.csv_format= "0.15", .expected_fixed_point = 150'000},
    FixedPointAcceptData{.csv_format= "1", .expected_fixed_point = 1'000'000},
    FixedPointAcceptData{.csv_format= "0", .expected_fixed_point = 0},
    FixedPointAcceptData{.csv_format= "0.000001", .expected_fixed_point = 1}
    ));

TEST_P(FixedPoint6DpFailureTest, Parse6DpFixedPointFailure) {
    auto [csv_format, expected_error] = GetParam();

    const auto result = Slipstream::Codec::ParseFixedPoint<6>(csv_format);

    ASSERT_FALSE(result.has_value());
    ASSERT_EQ(result.error(), expected_error);
}

INSTANTIATE_TEST_SUITE_P(Parse6DpFixedPointFailure, FixedPoint6DpFailureTest, testing::Values(
    FixedPointRejectData{.csv_format= "0.1234567", .expected_error = FixedPointParseError::TooManyDecimalValues}
    ));

