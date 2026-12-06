#pragma once

#include <cstdint>
#include <optional>

#include "slipstream/messages/gcmd.hpp"

namespace Slipstream::Server {

    struct L1Data {
        std::uint32_t bid_qty{0};
        std::uint32_t ask_qty{0};
        std::int64_t bid_px{0};
        std::int64_t ask_px{0};
        std::uint64_t ts_ns{0};
    };

    class L1Book {
    private:
         std::optional<L1Data> l1_data;
    public:

        void Update(const Messages::QuoteBody& quote) noexcept {
            if (!l1_data.has_value()) {
                l1_data = L1Data{};
            }
            auto& data = l1_data.value();
            data.bid_qty = quote.bid_qty;
            data.ask_qty = quote.ask_qty;
            data.bid_px = quote.bid_px;
            data.ask_px = quote.ask_px;
            data.ts_ns = quote.ts_ns;
        }

        [[nodiscard]] std::optional<L1Data> Top() const noexcept {
            return l1_data;
        }

    };
}
