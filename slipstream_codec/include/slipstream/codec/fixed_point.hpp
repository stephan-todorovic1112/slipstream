#pragma once

#include <algorithm>
#include <cctype>
#include <charconv>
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
        inline constexpr std::size_t PriceDecimalPlaces = 4;

        /*
        * Need to prevent signed integer overflow. Before multiplying left, it needs to be less than
        * (MAX_INT_64 - (10^N - 1) ) / (10^N)
        * for (LargestLeft * (10^N) + (10^N - 1)) to not overflow int64_t.
        *
        * Ex: N = 4,
        * LargestLeft < (MAX_INT_64 - 9,999) / 10,000 for (left * 10,000 + 9,999) to not overflow.
        */
        consteval std::int64_t CalcLargestLeft(const std::size_t max_decimal_values) {
            return (std::numeric_limits<std::int64_t>::max() - (Pow(10, max_decimal_values) - 1))
            / Pow(10, max_decimal_values);
        }

    }

    enum class FixedPointParseError : std::uint8_t {
        InvalidInput = 0,
        TooManyDecimalValues = 1,
    };


    namespace detail {

        // Are all characters digits, and we have a max of 1 decimal
        [[nodiscard]] inline bool IsValidFixedPoint(const std::string_view input) {
            if (input.empty()|| input == ".") { return false; }
            std::size_t decimal_counter{0};
            return std::ranges::none_of(input,
                [&decimal_counter](const unsigned char c) {
                    if (c == '.' && decimal_counter < 1) {
                        ++decimal_counter;
                        return false;
                    }
                    return !std::isdigit(c);
                });
        }
    }


    template <std::size_t DecimalPlaces = Constants::PriceDecimalPlaces>
    [[nodiscard]] std::expected<std::int64_t, FixedPointParseError> ParseFixedPoint(std::string_view input) {

        static constexpr std::int64_t LargestLeft = Constants::CalcLargestLeft(DecimalPlaces);

        // If input contains garbage (non-digits / multiple decimal points) --> Error
        if (const bool is_valid_input = detail::IsValidFixedPoint(input); !is_valid_input) {
            return std::unexpected{FixedPointParseError::InvalidInput};
        }

        std::int64_t result;
        const std::size_t decimal_point = input.find('.');

        // Case 1: No decimal point, ex: input = "101"
        if (decimal_point == std::string_view::npos) {
            if (auto [ptr, ec] = std::from_chars(input.data(), input.data() + input.size(), result);
                ec != std::errc() || result > LargestLeft) {
                return std::unexpected{FixedPointParseError::InvalidInput};
            }
            result *= Pow(10, DecimalPlaces);
            return result;
        }

        // Case 2: Decimal Point exists in input
        const std::size_t right_count = input.length() - decimal_point - 1;

        if (right_count > DecimalPlaces) {
            return std::unexpected{FixedPointParseError::TooManyDecimalValues};
        }

        std::int64_t left;
        if (auto [ptr, ec] =std::from_chars(input.data(), input.data() + decimal_point, left);
            ec != std::errc() || left > LargestLeft) {
            return std::unexpected{FixedPointParseError::InvalidInput};
        }

        std::int64_t right;
        if (auto [ptr, ec] = std::from_chars(input.data() + decimal_point + 1, input.data() + input.length(), right);
            ec != std::errc()) {
            return std::unexpected{FixedPointParseError::InvalidInput};
        }

        result = (left * Pow(10, DecimalPlaces ))
        + (right * Pow(10, DecimalPlaces - right_count));

        return result;
    }

}
