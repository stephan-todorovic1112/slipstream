#pragma once

#include <cstdint>

#include "slipstream/server/rolling_window.hpp"

namespace Slipstream::Server {

    struct QuotePayload {
        std::int64_t product; // (bid_px * bid_qty) + (ask_px * ask_qty)
        std::int64_t qty; // (bid_qty + ask_qty)

        bool operator==(const QuotePayload& rhs) const noexcept = default;

        QuotePayload& operator+=(const QuotePayload& rhs) noexcept {
            product += rhs.product;
            qty += rhs.qty;
            return *this;
        }

        QuotePayload& operator-=(const QuotePayload& rhs) noexcept {
            product -= rhs.product;
            qty -= rhs.qty;
            return *this;
        }
    };

    struct TradePayload {
        std::int64_t qty;

        bool operator==(const TradePayload& rhs) const noexcept = default;

        TradePayload& operator+=(const TradePayload& rhs) noexcept {
            qty += rhs.qty;
            return *this;
        }

        TradePayload& operator-=(const TradePayload& rhs) noexcept {
            qty -= rhs.qty;
            return *this;
        }
    };

    static_assert(IsValidPayload<QuotePayload>, "Quote Payload should is invalid");
    static_assert(IsValidPayload<TradePayload>, "Trade Payload should is invalid");

}
