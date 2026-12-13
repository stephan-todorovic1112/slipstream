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
        static constexpr std::int64_t BandScale = 1'000'000;
        static constexpr std::int64_t CapScale = 1'000'000;
        static constexpr std::int64_t BandDecimalPlaces = 2;
        static constexpr std::int64_t CapDecimalPlaces = 6;
    };

}

