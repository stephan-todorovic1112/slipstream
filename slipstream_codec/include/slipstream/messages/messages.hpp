#pragma once
#include <variant>

#include "slipstream/messages/gcmd.hpp"
#include "slipstream/messages/gcoe.hpp"

namespace Slipstream::Messages {
    using Body = std::variant<QuoteBody, TradeBody, HeartbeatBody, SessionControlBody, NewOrderBody,
                              ExecReportBody>;
}
