#pragma once
#include <bit>
#include <cstddef>
#include <cstdint>

static_assert(std::endian::native == std::endian::little);

namespace CodecConstants {
    constexpr std::size_t FrameHeaderBytes = 4;
    constexpr std::uint8_t VersionNumber = 1;
}