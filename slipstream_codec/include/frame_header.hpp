#pragma once
#include <cstdint>


enum class MsgType : std::uint8_t {
    QUOTE = 1,
    TRADE = 2,
    HEARTBEAT = 3,
    SESSION_CONTROL = 4,
    NEW_ORDER = 10,
    EXEC_REPORT = 11,
};

struct FrameHeader {
    std::uint16_t body_len;
    MsgType msg_type;
    std::uint8_t version;
};