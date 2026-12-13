#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include "slipstream/messages/gcmd.hpp"

#include "slipstream/server/rolling_window.hpp"
#include "slipstream/server/window_payloads.hpp"


namespace Slipstream::Server {

    // Adapter for RollingWindow for Quotes
    class RollingVwap {
    private:
        RollingWindow<QuotePayload> window;
    public:

        explicit RollingVwap(const std::size_t cap, const std::int64_t nanoseconds) : window(cap,nanoseconds) {}

        RollingVwap(const RollingVwap&) = delete;
        RollingVwap& operator=(const RollingVwap&) = delete;
        RollingVwap(RollingVwap&&) = delete;
        RollingVwap& operator=(RollingVwap&&) = delete;

        [[nodiscard]] bool Insert(const Messages::QuoteBody& quote, const std::int64_t arrived_at) {

            const bool result = window.Insert({
                .product = (quote.bid_px * quote.bid_qty) + (quote.ask_px * quote.ask_qty),
                .qty = (quote.bid_qty + quote.ask_qty),
            }, arrived_at);

            return result;
        }

        [[nodiscard]] std::size_t Count(const std::int64_t now_ns) noexcept {
            return window.Count(now_ns);
        }

        [[nodiscard]] std::optional<std::int64_t> GetVwap(const std::int64_t now_ns) {

            const auto result = window.GetWindowTotal(now_ns);
            if (!result.has_value()) {
                return std::nullopt;
            }

            const auto& quote_payload = result.value();

            return quote_payload.product / quote_payload.qty;
        }

        [[nodiscard]] std::optional<std::int64_t> GetTotalQty(const std::int64_t now_ns) {
            const auto result = window.GetWindowTotal(now_ns);
            if (!result.has_value()) {
                return std::nullopt;
            }

            const auto& quote_payload = result.value();

            return quote_payload.qty;
        }

        [[nodiscard]] bool IsFull() const noexcept {
            return window.IsFull();
        }

        [[nodiscard]] bool IsEmpty() const noexcept {
            return  window.IsEmpty();
        }

        [[nodiscard]] std::int64_t GetWindowNs() const noexcept { return window.GetWindowNs(); }

    };
}
