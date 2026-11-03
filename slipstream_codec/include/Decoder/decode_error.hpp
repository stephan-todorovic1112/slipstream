#pragma once
#include <cstdint>

enum class DecodeError : std::uint8_t {
    TYPE_LEN_MISMATCH = 1,
    INVALID_VERSION_NUMBER = 2,
    MALFORMED_MSG_TYPE = 3,
    ENUM_BYTE_OUT_OF_RANGE = 4,
};