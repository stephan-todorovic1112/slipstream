#include "slipstream/codec/decoder.hpp"

#include <cassert>
#include <cstddef>
#include <cstring>
#include <expected>
#include <optional>
#include <span>

#include "slipstream/codec/frame_header.hpp"
#include "slipstream/codec/msg_traits.hpp"
#include "slipstream/messages/gcmd.hpp"
#include "slipstream/messages/gcoe.hpp"

namespace Slipstream::Codec {

    namespace detail {

        [[nodiscard]] static bool IsValidMessageType(const MsgType& msg_type) {
            switch (msg_type) {
                case MsgType::Quote:
                    [[fallthrough]];
                case MsgType::Trade:
                    [[fallthrough]];
                case MsgType::Heartbeat:
                    [[fallthrough]];
                case MsgType::SessionControl:
                    [[fallthrough]];
                case MsgType::NewOrder:
                    [[fallthrough]];
                case MsgType::ExecReport:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] static bool IsValidAggressor(const Messages::Aggressor& aggressor) {
            switch (aggressor) {
                case Messages::Aggressor::Buyer:
                    [[fallthrough]];
                case Messages::Aggressor::Seller:
                    [[fallthrough]];
                case Messages::Aggressor::Unknown:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] static bool IsValidSessionState(const Messages::SessionState& state) {
            switch (state) {
                case Messages::SessionState::Open:
                    [[fallthrough]];
                case Messages::SessionState::Halt:
                    [[fallthrough]];
                case Messages::SessionState::Close:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] static bool IsValidSide(const Messages::Side& side) {
            switch (side) {
                case Messages::Side::Buy:
                    [[fallthrough]];
                case Messages::Side::Sell:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] static bool IsValidOrderStatus(const Messages::OrderStatus& order_status) {
            switch (order_status) {
                case Messages::OrderStatus::Accepted:
                    [[fallthrough]];
                case Messages::OrderStatus::Rejected:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] static bool IsValidReportStatus(const Messages::ReportStatus& report_status) {
            switch (report_status) {
                case Messages::ReportStatus::Ack:
                    [[fallthrough]];
                case Messages::ReportStatus::Fill:
                    [[fallthrough]];
                case Messages::ReportStatus::Partial:
                    [[fallthrough]];
                case Messages::ReportStatus::Reject:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] static bool IsValidReasonCode(const Messages::ReasonCode& reason_code) {
            switch (reason_code) {
                case Messages::ReasonCode::None:
                    [[fallthrough]];
                case Messages::ReasonCode::Risk:
                    [[fallthrough]];
                case Messages::ReasonCode::Price:
                    [[fallthrough]];
                case Messages::ReasonCode::Size:
                    [[fallthrough]];
                case Messages::ReasonCode::Throttle:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] static bool BodyLengthMatches(const MsgType& msg_type,
                                                    const std::uint16_t& length) {
            switch (msg_type) {
                case MsgType::Quote:
                    return MsgTraits<Messages::QuoteBody>::body_len == length;
                case MsgType::Trade:
                    return MsgTraits<Messages::TradeBody>::body_len == length;
                case MsgType::Heartbeat:
                    return MsgTraits<Messages::HeartbeatBody>::body_len == length;
                case MsgType::SessionControl:
                    return MsgTraits<Messages::SessionControlBody>::body_len == length;
                case MsgType::NewOrder:
                    return MsgTraits<Messages::NewOrderBody>::body_len == length;
                case MsgType::ExecReport:
                    return MsgTraits<Messages::ExecReportBody>::body_len == length;
                default:
                    return false;
            }
        }

        [[nodiscard]] static std::optional<DecodeError> IsValidHeader(const FrameHeader& header) {
            // Must run before TYPE_LEN_MISMATCH for correct result
            if (!IsValidMessageType(header.msg_type)) {
                return DecodeError::MalformedMsgType;
            }

            if (!BodyLengthMatches(header.msg_type, header.body_len)) {
                return DecodeError::TypeLenMismatch;
            }

            if (header.version != Constants::VersionNumber) {
                return DecodeError::InvalidVersionNumber;
            }

            return std::nullopt;
        }

        template <typename T>
            requires std::is_trivially_copyable_v<T>
        static void ReadField(T& field, const std::byte*& offset) {
            std::memcpy(&field, offset, sizeof(T));
            offset += sizeof(T);
        }
    }  // namespace detail

    [[nodiscard]] std::expected<Messages::Body, DecodeError> Decode(
        std::span<const std::byte> buffer) {
        assert(buffer.size() >= Codec::Constants::FrameHeaderBytes);

        const std::byte* offset = buffer.data();
        FrameHeader header;

        detail::ReadField(header.body_len, offset);
        detail::ReadField(header.msg_type, offset);
        detail::ReadField(header.version, offset);

        if (std::optional<DecodeError> error_result = detail::IsValidHeader(header);
            error_result.has_value()) {
            return std::unexpected{error_result.value()};
        }

        assert(buffer.size() == Codec::Constants::FrameHeaderBytes + header.body_len);

        Messages::Body body{};
        switch (header.msg_type) {
            case MsgType::Quote:
            {
                Messages::QuoteBody quote_body{};
                detail::ReadField(quote_body.symbol, offset);
                detail::ReadField(quote_body.ts_ns, offset);
                detail::ReadField(quote_body.bid_qty, offset);
                detail::ReadField(quote_body.bid_px, offset);
                detail::ReadField(quote_body.ask_qty, offset);
                detail::ReadField(quote_body.ask_px, offset);
                body.emplace<Messages::QuoteBody>(quote_body);
                break;
            }
            case MsgType::Trade:
            {
                Messages::TradeBody trade_body{};
                detail::ReadField(trade_body.symbol, offset);
                detail::ReadField(trade_body.ts_ns, offset);
                detail::ReadField(trade_body.qty, offset);
                detail::ReadField(trade_body.px, offset);
                detail::ReadField(trade_body.aggressor, offset);
                if (bool valid = detail::IsValidAggressor(trade_body.aggressor); !valid) {
                    return std::unexpected{DecodeError::EnumByteOutOfRange};
                }
                detail::ReadField(trade_body.trade_id, offset);
                body.emplace<Messages::TradeBody>(trade_body);
                break;
            }
            case MsgType::Heartbeat:
            {
                Messages::HeartbeatBody heartbeat_body{};
                detail::ReadField(heartbeat_body.ts_ns, offset);
                body.emplace<Messages::HeartbeatBody>(heartbeat_body);
                break;
            }
            case MsgType::SessionControl:
            {
                Messages::SessionControlBody session_control_body{};
                detail::ReadField(session_control_body.ts_ns, offset);
                detail::ReadField(session_control_body.state, offset);
                if (bool valid = detail::IsValidSessionState(session_control_body.state); !valid) {
                    return std::unexpected{DecodeError::EnumByteOutOfRange};
                }
                body.emplace<Messages::SessionControlBody>(session_control_body);
                break;
            }
            case MsgType::NewOrder:
            {
                Messages::NewOrderBody new_order_body{};
                detail::ReadField(new_order_body.client_order_id, offset);
                detail::ReadField(new_order_body.symbol, offset);
                detail::ReadField(new_order_body.status, offset);
                if (bool valid = detail::IsValidOrderStatus(new_order_body.status); !valid) {
                    return std::unexpected{DecodeError::EnumByteOutOfRange};
                }
                detail::ReadField(new_order_body.ts_ns, offset);
                detail::ReadField(new_order_body.trade_id, offset);
                detail::ReadField(new_order_body.side, offset);
                if (bool valid = Codec::detail::IsValidSide(new_order_body.side); !valid) {
                    return std::unexpected{DecodeError::EnumByteOutOfRange};
                }
                detail::ReadField(new_order_body.qty, offset);
                detail::ReadField(new_order_body.limit_px, offset);
                body.emplace<Messages::NewOrderBody>(new_order_body);
                break;
            }
            case MsgType::ExecReport:
            {
                Messages::ExecReportBody exec_report_body{};
                detail::ReadField(exec_report_body.client_order_id, offset);
                detail::ReadField(exec_report_body.ts_ns, offset);
                detail::ReadField(exec_report_body.status, offset);
                if (bool valid = detail::IsValidReportStatus(exec_report_body.status); !valid) {
                    return std::unexpected{DecodeError::EnumByteOutOfRange};
                }
                detail::ReadField(exec_report_body.filled_qty, offset);
                detail::ReadField(exec_report_body.avg_px, offset);
                detail::ReadField(exec_report_body.reason_code, offset);
                if (bool valid = detail::IsValidReasonCode(exec_report_body.reason_code); !valid) {
                    return std::unexpected{DecodeError::EnumByteOutOfRange};
                }
                body.emplace<Messages::ExecReportBody>(exec_report_body);
                break;
            }
        }

        return body;
    }

}  // namespace Slipstream::Codec
