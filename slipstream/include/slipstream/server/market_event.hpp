#pragma once

#include <cstring>
#include <cstdint>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>

#include "slipstream/messages/gcmd.hpp"

namespace Slipstream::Server {

    using MarketData = std::variant<Messages::QuoteBody, Messages::TradeBody, Messages::SessionState>;

    struct MarketEvent {
        MarketData event;
        std::int64_t arrived_at_ns;
    };

    /*
     * Message symbol is not null terminated, so we must compare with
     * strnlen with sizeof(symbol) so no more than 12 bytes are read
     * otherwise strnlen would scan until it finds null-terminator (never if all 12 are used)
     */
    [[nodiscard]] inline bool IsSymbolMatch(const MarketData& market_event, std::string_view expected) {
        return std::visit([expected](const auto& alt) ->bool {
            using TEvent = std::remove_cvref_t<decltype(alt)>;
            if constexpr (std::is_same_v<TEvent, Messages::QuoteBody> || std::is_same_v<TEvent, Messages::TradeBody>) {
                return std::string_view{alt.symbol, strnlen(alt.symbol, Messages::SymbolFieldMaxSize)} == expected;
            }
            std::unreachable();
        }, market_event);
    }

}
