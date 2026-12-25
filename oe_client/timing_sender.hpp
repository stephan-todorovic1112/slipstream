#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <variant>

#include "slipstream/messages/gcmd.hpp"
#include "slipstream/codec/decoder.hpp"
#include "slipstream/net/tcp_connection.hpp"
#include "slipstream/concurrency/spsc_queue.hpp"
#include "trade_metrics.hpp"

namespace OEClient {

    class TimingSender {
        private:
            const Slipstream::Net::TcpConnection& connection;
            Slipstream::Concurrency::SPSCQueue<TradeMetrics>& metrics_queue;
            mutable std::int64_t lost_sample_count{0};

            static std::int64_t GetTimestampNs() {
                return std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::steady_clock::now().time_since_epoch()).count();
            }
        public:

            explicit TimingSender(
                const Slipstream::Net::TcpConnection& tcp_connection,
                Slipstream::Concurrency::SPSCQueue<TradeMetrics>& queue)
            : connection(tcp_connection)
            , metrics_queue(queue) {}

            TimingSender(const TimingSender&) = delete;
            TimingSender& operator=(const TimingSender&) = delete;
            TimingSender(TimingSender&&) = delete;
            TimingSender& operator=(TimingSender&&) = delete;

        [[nodiscard]] std::optional<Slipstream::Net::TcpErrorResult> Send(const std::span<const std::byte> data) const {

            const auto decoded = Slipstream::Codec::Decode(data);

            if (!decoded.has_value()) {
                return connection.Send(data);
            }

            const std::int64_t timestamp = GetTimestampNs();

            if (const auto* trade_ptr = std::get_if<Slipstream::Messages::TradeBody>(&decoded.value());
                trade_ptr != nullptr)
            {
                if (const bool succeeded = metrics_queue.push({.trade_id = trade_ptr->trade_id, .send_time = timestamp });
                    !succeeded)
                {
                    ++lost_sample_count;
                }
            }

            return connection.Send(data);

        }

        std::int64_t GetLostSampleCount() const { return lost_sample_count; }
    };


}
