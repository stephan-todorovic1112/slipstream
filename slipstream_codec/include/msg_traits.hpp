#pragma once
#include <concepts>
#include "msg_type.hpp"
#include "GCMD/gcmd_msg.hpp"
#include "GCOE/gcoe_msg.hpp"

template<typename T>
struct msg_traits {};

// Market Data
template<>
struct msg_traits<QuoteBody> {
    static constexpr MsgType msg_type = MsgType::QUOTE;
    static constexpr std::uint16_t body_len = 44;
};

template<>
struct msg_traits<TradeBody> {
    static constexpr MsgType msg_type = MsgType::TRADE;
    static constexpr std::uint16_t body_len = 41;
};

template<>
struct msg_traits<HeartbeatBody> {
    static constexpr MsgType msg_type = MsgType::HEARTBEAT;
    static constexpr std::uint16_t body_len = 8;
};

template<>
struct msg_traits<SessionControlBody> {
    static constexpr MsgType msg_type = MsgType::SESSION_CONTROL;
    static constexpr std::uint16_t body_len = 9;
};

// Order Entry 

template<>
struct msg_traits<NewOrderBody> {
    static constexpr MsgType msg_type = MsgType::NEW_ORDER;
    static constexpr std::uint16_t body_len = 50;
};

template<>
struct msg_traits<ExecReportBody> {
    static constexpr MsgType msg_type = MsgType::EXEC_REPORT;
    static constexpr std::uint16_t body_len = 30;
};

template <typename T>
concept IsValidBody = requires
{
    requires std::same_as<decltype(msg_traits<T>::msg_type),const MsgType>;
    requires std::same_as<decltype(msg_traits<T>::body_len),const std::uint16_t>;
};