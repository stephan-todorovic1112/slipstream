#pragma once

#include <cstdint>
#include <expected>
#include <string_view>

namespace Slipstream::Codec {

    enum class FixedPointParseError : std::uint8_t {
        InvalidInput = 0,
        TooManyDecimalValues = 1,
    };

    [[nodiscard]] std::expected<std::int64_t, FixedPointParseError> ParseFixedPoint(std::string_view input);

}
