#pragma once
#include <cstdint>
#include "msg_type.hpp"

struct FrameHeader {
    std::uint16_t body_len;
    MsgType msg_type;
    std::uint8_t version;
};

