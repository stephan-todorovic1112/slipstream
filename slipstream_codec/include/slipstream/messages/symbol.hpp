#pragma once

#include <cstddef>
#include <cstring>
#include <span>
#include <string_view>

namespace Slipstream::Messages {

    inline constexpr std::size_t SymbolFieldMaxSize = 12;

    inline std::string_view FormatSymbol(const std::span<const char, SymbolFieldMaxSize> symbol) {
        return std::string_view{symbol.data(), strnlen( symbol.data(), symbol.size())};
    }

}
