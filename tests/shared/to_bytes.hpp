#pragma once

#include <array>
#include <cstddef>
#include <stdexcept>

namespace TestHelpers {

    template <typename... Args>
    consteval std::array<std::byte, sizeof...(Args)> ToBytes(Args... args) {
        if (((args > 0xFF || args < 0x00) || ...)) {
            throw std::out_of_range("Bytes must be in range 0x00 to 0xFF");
        }
        return {static_cast<std::byte>(args)...};
    }

}  // namespace TestHelpers
