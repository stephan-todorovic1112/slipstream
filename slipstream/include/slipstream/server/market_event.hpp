#pragma once

#include <cstdint>
#include <variant>

#include "slipstream/messages/gcmd.hpp"

namespace Slipstream::Server {

    using MarketData = std::variant<Messages::QuoteBody, Messages::TradeBody>;

    struct MarketEvent {
        MarketData event;
        std::int64_t arrived_at_ns;
    };

}
