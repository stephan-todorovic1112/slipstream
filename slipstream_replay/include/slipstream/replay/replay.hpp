#pragma once

#include <array>
#include <chrono>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>
#include <variant>

#include "slipstream/codec/encoder.hpp"
#include "slipstream/replay/csv_parse_error.hpp"
#include "slipstream/replay/csv_parser.hpp"
#include "slipstream/replay/schedule.hpp"

namespace Slipstream::Replay {

    template <typename TBody>
    concept SendableBody = std::same_as<TBody, Messages::QuoteBody> || std::same_as<TBody, Messages::TradeBody>;

    // std::convertible_to<bool> requires implicit and explict conversion to bool
    // but std::optional's conversion is explicit so we must use std::constructible_from
    template <typename TSender>
    concept Sendable = requires(TSender sender, const std::span<const std::byte> data) {
        requires std::constructible_from<bool, decltype(sender.Send(data))>;
    };

    template <typename TSender>
    requires Sendable<TSender>
    using ReplayError = std::variant<CsvErrorResult, SchedulerError,
    decltype(std::declval<const TSender&>().Send(std::declval<std::span<const std::byte>>()))>;

    template <typename TSender>
    requires Sendable<TSender>
    using ReplayResult = std::expected<void, ReplayError<TSender>>;

    // Create an Optional Concept for Printing
    template <typename T>
    struct is_optional : std::false_type {};

    template <typename T>
    struct is_optional<std::optional<T>> : std::true_type {};

    template <typename T>
    concept Optional = is_optional<std::remove_cvref_t<T>>::value;

    template <typename TSender>
    requires Sendable<TSender>
    void print_replay_error(const ReplayError<TSender>& replay_error) {
        std::visit([]<typename TError>(const TError& alternative) {
            if constexpr (Optional<TError>) {
                print_error(alternative.value());
            } else {
                print_error(alternative);
            }

        },replay_error);
    }

    namespace detail {
        inline std::uint64_t ExtractTimestamp(const std::variant<Messages::QuoteBody, Messages::TradeBody>& msg_body) {
            return std::visit([](const auto& alternative) { return alternative.ts_ns; }, msg_body);
        }

        template <typename TBody, typename TSender>
        requires SendableBody<TBody> && Sendable<TSender>
        ReplayResult<TSender> TryEncodeWaitAndSend(const TBody& msg_body,
            const TSender& sender,
            const std::chrono::time_point<std::chrono::steady_clock> start_time,
            const std::uint64_t ts_ns_0,
            const std::stop_token& stoken = std::stop_token{},
            const std::uint64_t speed = 1
            )
        {

            // Step 1: Encode
            constexpr std::size_t BUFFER_SIZE = Codec::Constants::FrameHeaderBytes + Codec::MsgTraits<TBody>::body_len;
            std::array<std::byte, BUFFER_SIZE> encode_buffer{};
            std::span encode_buffer_view{encode_buffer};
            const std::size_t bytes_written = Codec::Encode(msg_body, encode_buffer_view);

            // Step 2: Schedule
            const auto schedule_result = ScheduleMessage(msg_body.ts_ns, ts_ns_0, speed);
            if (!schedule_result.has_value()) {
                return std::unexpected{schedule_result.error()};
            }


            const auto offset = schedule_result.value();

            // Step 3: Wait
            Wait(start_time, offset, stoken);

            // Check stop_requested() before sending to avoid sending on closed socket
            if (stoken.stop_requested()) {
                return {};
            }

            // Step 4: Sender
            if (auto send_result = sender.Send(encode_buffer_view.first(bytes_written)); send_result) {
                return std::unexpected{send_result};
            }

            return {};

        }

    }  // namespace detail



    template <typename TBody, typename TSender>
    requires SendableBody<TBody> && Sendable<TSender>
    ReplayResult<TSender> Replay(
        CSVParser& parser,
        const TSender& sender,
        const std::chrono::time_point<std::chrono::steady_clock> start_time,
        const std::stop_token& stoken = std::stop_token{},
        const std::uint64_t speed = 1
        )
    {
        std::optional<std::uint64_t> timestamp_ns_0;

        while (true) {

            if (stoken.stop_requested()) {
                return {};
            }

            auto parsed_result = parser.ParseLine();

            // Parse Error
            if (!parsed_result.has_value()) {
                return std::unexpected{parsed_result.error()};
            }

            // End of File
            auto parsed_value = parsed_result.value();
            if (!parsed_value.has_value()) {
                return {};
            }

            // Variant
            const auto parsed_body = parsed_value.value();

            // Initialize on first loop
            if (!timestamp_ns_0.has_value()) {
                timestamp_ns_0 = detail::ExtractTimestamp(parsed_body);
            }

            auto msg_body = std::get_if<TBody>(&parsed_body);

            // Skip over incorrect body type
            if (!msg_body) {
                continue;
            }

            // Return Error if any
            if (auto result =
                detail::TryEncodeWaitAndSend(
                    *msg_body,
                    sender,
                    start_time,
                    timestamp_ns_0.value(),
                    stoken,
                    speed);
                !result.has_value())
            {
                return std::unexpected{result.error()};
            }
        }
    }
}  // namespace Slipstream::Replay
