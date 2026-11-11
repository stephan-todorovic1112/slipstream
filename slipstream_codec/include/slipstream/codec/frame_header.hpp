#pragma once
#include <bit>
#include <cstddef>
#include <cstdint>

#include "slipstream/codec/msg_type.hpp"

namespace Slipstream::Codec {

    // Every Encode + Decode path needs to assert little endian, and they all include this file.
    static_assert(std::endian::native == std::endian::little);

    struct FrameHeader {
        std::uint16_t body_len;
        MsgType msg_type;
        std::uint8_t version;
    };

    namespace Constants {
        inline constexpr std::size_t FrameHeaderBytes = 4;
        inline constexpr std::uint8_t VersionNumber = 1;
        static_assert(FrameHeaderBytes == sizeof(FrameHeader::body_len) +
                                              sizeof(FrameHeader::msg_type) +
                                              sizeof(FrameHeader::version),
                      "Invalid Frame Header Size.");
    }  // namespace Constants

}  // namespace Slipstream::Codec
