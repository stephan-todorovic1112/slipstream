#pragma once

#include <cstdint>
#include <cstdio>
#include <print>
#include <string_view>
#include <utility>

namespace Slipstream::Codec {

    enum class DecodeError : std::uint8_t {
        TypeLenMismatch = 1,
        InvalidVersionNumber = 2,
        MalformedMsgType = 3,
        EnumByteOutOfRange = 4,
    };

    [[nodiscard]] constexpr std::string_view describe(const DecodeError decode_error) noexcept {
        using enum DecodeError;
        switch (decode_error) {
            case TypeLenMismatch:       return "message type did not match expected length";
            case InvalidVersionNumber:  return "invalid version number";
            case MalformedMsgType:      return "malformed message type";
            case EnumByteOutOfRange:    return "an enum was out of range";
        }
        return "unknown error";
    }

    inline void print_error(const DecodeError decode_error) {
        const auto code = std::to_underlying(decode_error);
        std::println(stderr,"Decode Error: {} (code {})", describe(decode_error), code);
    }

}
