#pragma once

#include <cstddef>
#include <cstdint>
#include <chrono>
#include <memory>
#include <optional>
#include <vector>

#include "slipstream/messages/gcmd.hpp"

namespace Slipstream::Server {

    inline constexpr std::int64_t ExpectedSlotSize = 24;

    class RollingVwap {
    private:
        struct Slot {
            std::int64_t ts_ns;   // Caller calculates on Quote Arrival
            std::int64_t product; // (bid_px * bid_qty) + (ask_px * ask_qty)
            std::int64_t qty_sum; // (bid_qty + ask_qty)
        };

        static_assert(sizeof(Slot) == ExpectedSlotSize, "Slot size doesn't match expected");

        std::vector<Slot> buffer;
        std::size_t capacity;
        std::size_t next{0};
        std::size_t count{0};
        std::int64_t product_total{0};
        std::int64_t qty_total{0};
        std::int64_t window_ns;

        bool Evict(const std::int64_t now_ns) {

            if (IsEmpty()) {
                return false;
            }

            std::size_t eviction_idx = (next >= count) ? next-count : next + capacity - count;

            // Must check count first otherwise we might read a destroyed index -> UB
            while (count > 0 && buffer[eviction_idx].ts_ns < now_ns - window_ns) {
                product_total -= buffer[eviction_idx].product;
                qty_total -= buffer[eviction_idx].qty_sum;
                std::destroy_at(&buffer[eviction_idx]);
                --count;
                eviction_idx = (eviction_idx + 1) % capacity;
            }

            return true;
        }

    public:
        explicit RollingVwap(const std::size_t cap, const std::int64_t nanoseconds)
            : buffer(cap)
            , capacity(cap)
            , window_ns(nanoseconds) {}

        RollingVwap(const RollingVwap&) = delete;
        RollingVwap& operator=(const RollingVwap&) = delete;
        RollingVwap(RollingVwap&&) = delete;
        RollingVwap& operator=(RollingVwap&&) = delete;

        [[nodiscard]] bool Insert(const Messages::QuoteBody& quote, const std::int64_t arrived_at) {

            // Use arrived_at as now to evict anything outside the window
            Evict(arrived_at);

            if (IsFull()) {
                return false;
            }

            std::int64_t product = ((quote.bid_px * quote.bid_qty) + (quote.ask_px * quote.ask_qty));
            std::int64_t qty = (quote.bid_qty + quote.ask_qty);

            std::construct_at(&buffer[next],
                arrived_at,
                product,
                qty
            );

            product_total += product;
            qty_total += qty;

            ++count;
            next = (next + 1) % capacity;

            return true;

        }

        [[nodiscard]] std::optional<std::int64_t> GetVwap(const std::int64_t now_ns) {
            // Edge Case: Everything was evicted and qty_total = 0 -> division by zero below -> UB
            if (!Evict(now_ns) || IsEmpty()) {
                return std::nullopt;
            }

            // Integer Division Rounds down, this is fine
            return product_total / qty_total;
        }

        [[nodiscard]] bool IsFull() const noexcept {
            return count == capacity;
        }
        [[nodiscard]] bool IsEmpty() const noexcept { return count == 0; }

    };
}
