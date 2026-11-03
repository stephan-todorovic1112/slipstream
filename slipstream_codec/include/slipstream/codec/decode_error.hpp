#pragma once
#include <cstdint>

namespace Slipstream::Codec {

    enum class DecodeError : std::uint8_t {
        TypeLenMismatch = 1,
        InvalidVersionNumber = 2,
        MalformedMsgType = 3,
        EnumByteOutOfRange = 4,
    };

}
