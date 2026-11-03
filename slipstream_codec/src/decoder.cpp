#include "Decoder/decoder.hpp"
#include "GCMD/gcmd_msg.hpp"
#include "GCOE/gcoe_msg.hpp"
#include "codec_constants.hpp"
#include "frame_header.hpp"
#include "msg_traits.hpp"
#include <cassert>
#include <cstddef>
#include <cstring>
#include <expected>
#include <optional>
#include <span>


namespace Codec {

    namespace detail {

        [[nodiscard]] static bool IsValidMessageType(const MsgType& msg_type) {
            switch (msg_type) {
                case MsgType::QUOTE:
                    [[fallthrough]];
                case MsgType::TRADE:
                    [[fallthrough]];
                case MsgType::HEARTBEAT:
                    [[fallthrough]];
                case MsgType::SESSION_CONTROL:
                    [[fallthrough]];
                case MsgType::NEW_ORDER:
                    [[fallthrough]];
                case MsgType::EXEC_REPORT:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] static bool IsValidAggressor(const Aggressor& aggressor) {
                switch (aggressor) {
                case Aggressor::BUYER:
                    [[fallthrough]];
                case Aggressor::SELLER:
                    [[fallthrough]];
                case Aggressor::UNKNOWN:
                    return true;
                default:
                    return false;
                }
            }

        [[nodiscard]] static bool IsValidState(const State& state) {
            switch (state) {
                case State::OPEN:
                    [[fallthrough]];
                case State::HALT:
                    [[fallthrough]];
                case State::CLOSE:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] static bool IsValidSide(const Side& side) {
            switch (side) {
                case Side::BUY:
                    [[fallthrough]];
                case Side::SELL:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] static bool IsValidOrderStatus(const OrderStatus& order_status) {
            switch (order_status) {
                case OrderStatus::ACCEPTED:
                    [[fallthrough]];
                case OrderStatus::REJECTED:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] static bool IsValidReportStatus(const ReportStatus& report_status) {
            switch (report_status) {
                case ReportStatus::ACK:
                    [[fallthrough]];
                case ReportStatus::FILL:
                    [[fallthrough]];
                case ReportStatus::PARTIAL:
                    [[fallthrough]];
                case ReportStatus::REJECT:
                    return true;
                default:
                    return false;
            }
        }

        [[nodiscard]] static bool IsValidReasonCode(const ReasonCode& reason_code) {
            switch (reason_code) {
                case ReasonCode::NONE:
                    [[fallthrough]];
                case ReasonCode::RISK:
                    [[fallthrough]];
                case ReasonCode::PRICE:
                    [[fallthrough]];
                case ReasonCode::SIZE:
                    [[fallthrough]];
                case ReasonCode::THROTTLE:
                    return true;
                default:
                    return false;
                }
        }
    
        [[nodiscard]] static bool BodyLengthMatches(const MsgType& msg_type, const std::uint16_t& length) {
            switch (msg_type) {
                case MsgType::QUOTE:
                    return msg_traits<QuoteBody>::body_len == length;
                case MsgType::TRADE:
                    return msg_traits<TradeBody>::body_len == length;
                case MsgType::HEARTBEAT:
                    return msg_traits<HeartbeatBody>::body_len == length;
                case MsgType::SESSION_CONTROL:
                    return msg_traits<SessionControlBody>::body_len == length;
                case MsgType::NEW_ORDER:
                    return msg_traits<NewOrderBody>::body_len == length;
                case MsgType::EXEC_REPORT:
                    return msg_traits<ExecReportBody>::body_len == length;
                default:
                    return false;
            }
        }

        [[nodiscard]] static std::optional<DecodeError> IsValidHeader(const FrameHeader& header) {

            // Must run before TYPE_LEN_MISMATCH for correct result
            if (!IsValidMessageType(header.msg_type)) {
                return DecodeError::MALFORMED_MSG_TYPE;
            }

            if (!BodyLengthMatches(header.msg_type, header.body_len)) {
                return DecodeError::TYPE_LEN_MISMATCH;
            }

            if (header.version != Constants::VERSION_NUMBER) {
                return DecodeError::INVALID_VERSION_NUMBER;
            }



            return std::nullopt;
        }
    
        template <typename T>
        requires std::is_trivially_copyable_v<T>
        static void ReadField(T& Field, const std::byte*& Offset) {
            std::memcpy(&Field, Offset, sizeof(T));
            Offset += sizeof(T);
        }
    }


    [[nodiscard]] std::expected<Body, DecodeError> Decode(std::span<const std::byte> buffer) {

        assert(buffer.size() >= Codec::Constants::FRAME_HEADER_BYTES);
        const std::byte *offset = buffer.data();
        FrameHeader header;
        detail::ReadField(header.body_len, offset);
        detail::ReadField(header.msg_type, offset);
        detail::ReadField(header.version, offset);

        if (std::optional<DecodeError> error_result = detail::IsValidHeader(header); error_result.has_value()) {
	    return std::unexpected{error_result.value()};
        }

        assert(buffer.size() ==
               Codec::Constants::FRAME_HEADER_BYTES + header.body_len);

        Body body;
        switch (header.msg_type) {
        case MsgType::QUOTE:
	    QuoteBody quote_body;
	    detail::ReadField(quote_body.symbol, offset);
	    detail::ReadField(quote_body.ts_ns, offset);
	    detail::ReadField(quote_body.bid_qty, offset);
	    detail::ReadField(quote_body.bid_px, offset);
	    detail::ReadField(quote_body.ask_qty, offset);
	    detail::ReadField(quote_body.ask_px, offset);
	    body.emplace<QuoteBody>(quote_body);
	    break;
        case MsgType::TRADE:
	    TradeBody trade_body;
	    detail::ReadField(trade_body.symbol, offset);
	    detail::ReadField(trade_body.ts_ns, offset);
	    detail::ReadField(trade_body.qty, offset);
	    detail::ReadField(trade_body.px, offset);
	    detail::ReadField(trade_body.aggressor, offset);
	    if (bool valid =
	            Codec::detail::IsValidAggressor(trade_body.aggressor);
	        !valid) {
	        return std::unexpected{DecodeError::ENUM_BYTE_OUT_OF_RANGE};
	    }
	    detail::ReadField(trade_body.id, offset);
	    body.emplace<TradeBody>(trade_body);
	    break;
        case MsgType::HEARTBEAT:
	    HeartbeatBody heartbeat_body;
	    detail::ReadField(heartbeat_body.ts_ns, offset);
	    body.emplace<HeartbeatBody>(heartbeat_body);
	    break;
        case MsgType::SESSION_CONTROL:
	    SessionControlBody session_control_body;
	    detail::ReadField(session_control_body.ts_ns, offset);
	    detail::ReadField(session_control_body.state, offset);
	    if (bool valid =
	            Codec::detail::IsValidState(session_control_body.state);
	        !valid) {
	        return std::unexpected{DecodeError::ENUM_BYTE_OUT_OF_RANGE};
	    }
	    body.emplace<SessionControlBody>(session_control_body);
	    break;
        case MsgType::NEW_ORDER:
	    NewOrderBody new_order_body;
	    detail::ReadField(new_order_body.client_order_id, offset);
	    detail::ReadField(new_order_body.symbol, offset);
	    detail::ReadField(new_order_body.status, offset);
	    if (bool valid =
	            Codec::detail::IsValidOrderStatus(new_order_body.status);
	        !valid) {
	        return std::unexpected{DecodeError::ENUM_BYTE_OUT_OF_RANGE};
	    }
	    detail::ReadField(new_order_body.ts_ns, offset);
	    detail::ReadField(new_order_body.trade_id, offset);
	    detail::ReadField(new_order_body.side, offset);
	    if (bool valid = Codec::detail::IsValidSide(new_order_body.side);
	        !valid) {
	        return std::unexpected{DecodeError::ENUM_BYTE_OUT_OF_RANGE};
	    }
	    detail::ReadField(new_order_body.qty, offset);
	    detail::ReadField(new_order_body.limit_px, offset);
	    body.emplace<NewOrderBody>(new_order_body);
	    break;
        case MsgType::EXEC_REPORT:
	    ExecReportBody exec_report_body;
	    detail::ReadField(exec_report_body.client_order_id, offset);
	    detail::ReadField(exec_report_body.ts_ns, offset);
	    detail::ReadField(exec_report_body.status, offset);
	    if (bool valid =
	            Codec::detail::IsValidReportStatus(exec_report_body.status);
	        !valid) {
	        return std::unexpected{DecodeError::ENUM_BYTE_OUT_OF_RANGE};
	    }
	    detail::ReadField(exec_report_body.filled_qty, offset);
	    detail::ReadField(exec_report_body.avg_px, offset);
	    detail::ReadField(exec_report_body.reason_code, offset);
	    if (bool valid = Codec::detail::IsValidReasonCode(
	            exec_report_body.reason_code);
	        !valid) {
	        return std::unexpected{DecodeError::ENUM_BYTE_OUT_OF_RANGE};
	    }
	    body.emplace<ExecReportBody>(exec_report_body);
	    break;
        }

        return body;
    }

}

