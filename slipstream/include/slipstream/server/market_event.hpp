#pragma once

#include <variant>

#include "slipstream/messages/gcmd.hpp"

namespace Slipstream::Server {

    using MarketEvent = std::variant<Messages::QuoteBody, Messages::TradeBody>;

}
