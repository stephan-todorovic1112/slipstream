#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <string_view>

namespace Slipstream::Codec {

    // Use binary exponentiation to avoid floating point overhead of std::pow
    [[nodiscard]] constexpr std::int64_t Pow(std::int64_t base, std::size_t exponent) {
        std::int64_t result = 1;
        while (exponent > 0) {
            // Is Exponent Odd?
            if (exponent & 1) {
                result *= base;
            }
            // Square the base and Divide exponent by 2
            base *= base;
            exponent >>= 1;
        }
        return result;
    }

    namespace Constants {
        static constexpr std::size_t MaxDecimalValues = 4;

        // Need to prevent signed integer overflow. Before multiplying left, it needs to be less than
        // (MAX_INT_64 - 9,999) / 10,000 for (left * 10,000 + 9,999) to not overflow.
        constexpr std::int64_t LargestLeft =
            (std::numeric_limits<std::int64_t>::max() - (Pow(10, MaxDecimalValues) - 1))
            / Pow(10, MaxDecimalValues);

    }

    enum class FixedPointParseError : std::uint8_t {
        InvalidInput = 0,
        TooManyDecimalValues = 1,
    };

    [[nodiscard]] std::expected<std::int64_t, FixedPointParseError> ParseFixedPoint(std::string_view input);

}
