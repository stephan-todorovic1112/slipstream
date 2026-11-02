#pragma once
#include <span>
#include <cstring>
#include <type_traits>
#include "codec_constants.hpp"
#include "msg_traits.hpp"
#include "frame_header.hpp"

namespace Codec {

    namespace detail {
        constexpr std::size_t FrameHeaderSize = sizeof(FrameHeader::body_len) + sizeof(FrameHeader::msg_type) + sizeof(FrameHeader::version);

        template <typename T>
        requires std::is_trivially_copyable_v<T>
        void WriteField(const T& Field, std::byte*& Offset) {
            std::memcpy(Offset, &Field, sizeof(T));
            Offset += sizeof(T);
        }
    }


    template <typename MsgBody, std::size_t N>
    requires IsValidBody<MsgBody>
    std::size_t Encode(const MsgBody& Body, std::span<std::byte, N> buffer) {

        static_assert(N != std::dynamic_extent, "Buffer must be of fixed size.");
        static_assert(N >= CodecConstants::FrameHeaderBytes + msg_traits<MsgBody>::body_len, "Buffer too small for this message type.");
        static_assert(detail::FrameHeaderSize == CodecConstants::FrameHeaderBytes, "Invalid Frame Header Size.");

        std::byte* offset = buffer.data();

        const FrameHeader header {
            .body_len = msg_traits<MsgBody>::body_len,
            .msg_type = msg_traits<MsgBody>::msg_type,
            .version = CodecConstants::VersionNumber,
        };

        detail::WriteField(header.body_len, offset);
        detail::WriteField(header.msg_type, offset);
        detail::WriteField(header.version, offset);

        if constexpr (std::same_as<MsgBody,QuoteBody>) {

            detail::WriteField(Body.symbol, offset);
            detail::WriteField(Body.ts_ns, offset);
            detail::WriteField(Body.bid_qty, offset);
            detail::WriteField(Body.bid_px, offset);
            detail::WriteField(Body.ask_qty, offset);
            detail::WriteField(Body.ask_px, offset);

        } else if constexpr (std::same_as<MsgBody,TradeBody>) {

            detail::WriteField(Body.symbol, offset);
            detail::WriteField(Body.ts_ns, offset);
            detail::WriteField(Body.qty, offset);
            detail::WriteField(Body.px, offset);
            detail::WriteField(Body.aggressor, offset);
            detail::WriteField(Body.id, offset);

        } else if constexpr (std::same_as<MsgBody,HeartbeatBody>) {

            detail::WriteField(Body.ts_ns, offset);

        } else if constexpr (std::same_as<MsgBody,SessionControlBody>) {

            detail::WriteField(Body.ts_ns, offset);
            detail::WriteField(Body.state, offset);

        } else if constexpr (std::same_as<MsgBody,NewOrderBody>) {

            detail::WriteField(Body.client_order_id, offset);
            detail::WriteField(Body.symbol, offset);
            detail::WriteField(Body.status, offset);
            detail::WriteField(Body.ts_ns, offset);
            detail::WriteField(Body.trade_id, offset);
            detail::WriteField(Body.side, offset);
            detail::WriteField(Body.qty, offset);
            detail::WriteField(Body.limit_px, offset);

        } else if constexpr (std::same_as<MsgBody,ExecReportBody>) {

            detail::WriteField(Body.client_order_id, offset);
            detail::WriteField(Body.ts_ns, offset);
            detail::WriteField(Body.status, offset);
            detail::WriteField(Body.filled_qty, offset);
            detail::WriteField(Body.avg_px, offset);
            detail::WriteField(Body.reason_code, offset);

        } else {
            static_assert(false, "Unsupported Message Type.");
        }

        return static_cast<std::size_t>(offset - buffer.data());
    }
}