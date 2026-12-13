#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <type_traits>
#include <vector>

namespace Slipstream::Server {

    inline constexpr std::int64_t MaxSlotSize = 24;

    template <typename Payload>
    concept IsValidPayload = requires (Payload a, const Payload& b)
    {
        requires std::is_default_constructible_v<Payload>;
        requires std::is_trivially_copyable_v<Payload>;
        { a += b } noexcept -> std::same_as<Payload&>;
        { a -= b } noexcept -> std::same_as<Payload&>;
    };

    template <typename Payload>
    requires IsValidPayload<Payload>
    class RollingWindow {
    private:
        struct Slot {
            std::int64_t ts_ns;
            Payload payload;
        };

        static_assert(sizeof(Slot) <= MaxSlotSize, "Slot size larger than maximum allowed");

        std::vector<Slot> buffer;
        Payload total{};
        std::size_t capacity;
        std::size_t next{0};
        std::size_t count{0};
        std::int64_t window_ns;

        bool Evict(const std::int64_t now_ns) noexcept {

            if (IsEmpty()) {
                return false;
            }

            std::size_t eviction_idx = (next >= count) ? next - count : next + capacity - count;

            while (count > 0 && buffer[eviction_idx].ts_ns < now_ns - window_ns) {
                total -= buffer[eviction_idx].payload;
                --count;
                eviction_idx = (eviction_idx + 1) % capacity;
            }

            return true;
        }

    public:

        explicit RollingWindow(const std::size_t cap, const std::int64_t nanoseconds)
            : buffer(cap)
            , capacity(cap)
            , window_ns(nanoseconds) {}

        RollingWindow(const RollingWindow&) = delete;
        RollingWindow& operator=(const RollingWindow&) = delete;
        RollingWindow(RollingWindow&&) = delete;
        RollingWindow& operator=(RollingWindow&&) = delete;

        [[nodiscard]] bool Insert(const Payload& payload, const std::int64_t arrived_at) {

            Evict(arrived_at);

            if (IsFull()) {
                return false;
            }

            buffer[next] = Slot{.ts_ns = arrived_at, .payload = payload};
            total += payload;

            ++count;
            next = (next + 1) % capacity;

            return true;
        }

        [[nodiscard]] std::size_t Count(const std::int64_t now_ns) noexcept {
            Evict(now_ns);
            return count;
        }

        [[nodiscard]] std::optional<Payload> GetWindowTotal(const std::int64_t now_ns) {

            if (!Evict(now_ns) || IsEmpty()) {
                return std::nullopt;
            }

            return total;
        }

        [[nodiscard]] bool IsFull() const noexcept {
            return count == capacity;
        }

        [[nodiscard]] bool IsEmpty() const noexcept {
            return count == 0;
        }

        [[nodiscard]] std::int64_t GetWindowNs() const noexcept { return window_ns; }

    };
}
