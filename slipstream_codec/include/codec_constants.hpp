#pragma once
#include <bit>
#include <cstddef>
#include <cstdint>

static_assert(std::endian::native == std::endian::little);

namespace Codec::Constants {
    constexpr std::size_t FRAME_HEADER_BYTES = 4;
    constexpr std::uint8_t VERSION_NUMBER = 1;
}