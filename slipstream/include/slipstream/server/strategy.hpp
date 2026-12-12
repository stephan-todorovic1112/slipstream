#pragma once

#include <cstdint>
#include <string>

namespace Slipstream::Server {

    struct Strategy {
        std::string symbol;
        std::int64_t max_quantity{};
        std::int64_t participation_cap{};
        std::int64_t vwap_window_ms{};
        std::int64_t band_bps{};
    };

}

