#pragma once
#include <concepts>

#include "slipstream/codec/msg_type.hpp"
#include "slipstream/messages/gcmd.hpp"
#include "slipstream/messages/gcoe.hpp"

namespace Slipstream::Codec {

    template <typename T>
    struct MsgTraits {};

    // Market Data
    template <>
    struct MsgTraits<Messages::QuoteBody> {
        static constexpr MsgType msg_type = MsgType::Quote;
        static constexpr std::uint16_t body_len = 44;
    };

    template <>
    struct MsgTraits<Messages::TradeBody> {
        static constexpr MsgType msg_type = MsgType::Trade;
        static constexpr std::uint16_t body_len = 41;
    };

    template <>
    struct MsgTraits<Messages::HeartbeatBody> {
        static constexpr MsgType msg_type = MsgType::Heartbeat;
        static constexpr std::uint16_t body_len = 8;
    };

    template <>
    struct MsgTraits<Messages::SessionControlBody> {
        static constexpr MsgType msg_type = MsgType::SessionControl;
        static constexpr std::uint16_t body_len = 9;
    };

    // Order Entry

    template <>
    struct MsgTraits<Messages::NewOrderBody> {
        static constexpr MsgType msg_type = MsgType::NewOrder;
        static constexpr std::uint16_t body_len = 50;
    };

    template <>
    struct MsgTraits<Messages::ExecReportBody> {
        static constexpr MsgType msg_type = MsgType::ExecReport;
        static constexpr std::uint16_t body_len = 30;
    };

    template <typename T>
    concept IsValidBody = requires {
        requires std::same_as<decltype(MsgTraits<T>::msg_type), const MsgType>;
        requires std::same_as<decltype(MsgTraits<T>::body_len), const std::uint16_t>;
    };

}  // namespace Slipstream::Codec
