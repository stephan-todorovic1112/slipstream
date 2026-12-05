#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <type_traits>


namespace Slipstream::Concurrency {

    static constexpr std::size_t DefaultCapacity = 64;

    // Cache Line size for x86-64
    // std::hardware_destructive_interference_size triggers warning under (-Wiinterference-size)
    static constexpr std::size_t CacheLineSize = 64;

    template <typename T, std::size_t Capacity = DefaultCapacity>
    requires std::is_default_constructible_v<T> && (Capacity >= 2)
    class SPSCQueue {
    private:
        std::array<T, Capacity> data_{};
        alignas(CacheLineSize) std::atomic<std::size_t> read_idx_{0};
        alignas(CacheLineSize) std::size_t read_idx_cached_{0};
        alignas(CacheLineSize) std::atomic<std::size_t> write_idx_{0};
        alignas(CacheLineSize) std::size_t write_idx_cached_{0};
    public:

        SPSCQueue() = default;
        SPSCQueue(const SPSCQueue&) = delete;
        SPSCQueue& operator=(const SPSCQueue&) = delete;
        SPSCQueue(SPSCQueue&&) = delete;
        SPSCQueue& operator=(SPSCQueue&&) = delete;


        bool push(T item) {
            const auto write_idx = write_idx_.load(std::memory_order_relaxed);
            std::size_t next_write_idx = write_idx + 1;

            // If we're out of bounds -> wrap around
            if (next_write_idx >= Capacity) {
                next_write_idx = 0;
            }

            // Check for Full (Write + 1 == Read)
            if (next_write_idx == read_idx_cached_) {
                read_idx_cached_ = read_idx_.load(std::memory_order_acquire);
                if (next_write_idx == read_idx_cached_) {
                    return false;
                }
            }
            data_[write_idx] = item;
            write_idx_.store(next_write_idx, std::memory_order_release);
            return true;
        }

        bool pop(T& out_item) {
            const auto read_idx = read_idx_.load(std::memory_order_relaxed);

            // Check for Empty (Read == Write)
            if (read_idx == write_idx_cached_) {
                write_idx_cached_ = write_idx_.load(std::memory_order_acquire);
                if (read_idx == write_idx_cached_) {
                    return false;
                }
            }

            out_item = data_[read_idx];

            std::size_t next_read_idx = read_idx + 1;

            // Out of Bounds -> Wrap Around
            if (next_read_idx >= Capacity) {
                next_read_idx = 0;
            }

            read_idx_.store(next_read_idx, std::memory_order_release);

            return true;
        }

        constexpr std::size_t GetCapacity() { return Capacity; }

    };
}
