#pragma once
#include <concepts>
#include <cstddef>
#include <cstring>
#include <span>
#include <type_traits>

#include "slipstream/codec/frame_header.hpp"
#include "slipstream/codec/msg_traits.hpp"

namespace Slipstream::Codec {

    namespace detail {

        template <typename T>
            requires std::is_trivially_copyable_v<T>
        void WriteField(const T& field, std::byte*& offset) {
            std::memcpy(offset, &field, sizeof(T));
            offset += sizeof(T);
        }
    }  // namespace detail

    template <typename MsgBody, std::size_t N>
        requires IsValidBody<MsgBody>
    std::size_t Encode(const MsgBody& message_body, std::span<std::byte, N> buffer) {
        static_assert(N != std::dynamic_extent, "Buffer must be of fixed size.");
        static_assert(N >= Constants::FrameHeaderBytes + MsgTraits<MsgBody>::body_len,
                      "Buffer too small for this message type.");

        std::byte* offset = buffer.data();

        const FrameHeader header{
            .body_len = MsgTraits<MsgBody>::body_len,
            .msg_type = MsgTraits<MsgBody>::msg_type,
            .version = Constants::VersionNumber,
        };

        detail::WriteField(header.body_len, offset);
        detail::WriteField(header.msg_type, offset);
        detail::WriteField(header.version, offset);

        if constexpr (std::same_as<MsgBody, Messages::QuoteBody>) {
            detail::WriteField(message_body.symbol, offset);
            detail::WriteField(message_body.ts_ns, offset);
            detail::WriteField(message_body.bid_qty, offset);
            detail::WriteField(message_body.bid_px, offset);
            detail::WriteField(message_body.ask_qty, offset);
            detail::WriteField(message_body.ask_px, offset);

        } else if constexpr (std::same_as<MsgBody, Messages::TradeBody>) {
            detail::WriteField(message_body.symbol, offset);
            detail::WriteField(message_body.ts_ns, offset);
            detail::WriteField(message_body.qty, offset);
            detail::WriteField(message_body.px, offset);
            detail::WriteField(message_body.aggressor, offset);
            detail::WriteField(message_body.trade_id, offset);

        } else if constexpr (std::same_as<MsgBody, Messages::HeartbeatBody>) {
            detail::WriteField(message_body.ts_ns, offset);

        } else if constexpr (std::same_as<MsgBody, Messages::SessionControlBody>) {
            detail::WriteField(message_body.ts_ns, offset);
            detail::WriteField(message_body.state, offset);

        } else if constexpr (std::same_as<MsgBody, Messages::NewOrderBody>) {
            detail::WriteField(message_body.client_order_id, offset);
            detail::WriteField(message_body.symbol, offset);
            detail::WriteField(message_body.status, offset);
            detail::WriteField(message_body.ts_ns, offset);
            detail::WriteField(message_body.trade_id, offset);
            detail::WriteField(message_body.side, offset);
            detail::WriteField(message_body.qty, offset);
            detail::WriteField(message_body.limit_px, offset);

        } else if constexpr (std::same_as<MsgBody, Messages::ExecReportBody>) {
            detail::WriteField(message_body.client_order_id, offset);
            detail::WriteField(message_body.ts_ns, offset);
            detail::WriteField(message_body.status, offset);
            detail::WriteField(message_body.filled_qty, offset);
            detail::WriteField(message_body.avg_px, offset);
            detail::WriteField(message_body.reason_code, offset);

        } else {
            static_assert(false, "Unsupported Message Type.");
        }

        return static_cast<std::size_t>(offset - buffer.data());
    }
}  // namespace Slipstream::Codec
