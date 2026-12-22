#pragma once

#include <cstdint>

#include "slipstream/messages/gcoe.hpp"

namespace Slipstream::Server {

    struct OrderEvent {
        Messages::NewOrderBody order;
        std::int64_t arrived_at_ns;
    };
}
