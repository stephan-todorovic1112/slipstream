#pragma once
#include <cstdint>

namespace Slipstream::Codec {

    enum class MsgType : std::uint8_t {
        Quote = 1,
        Trade = 2,
        Heartbeat = 3,
        SessionControl = 4,
        NewOrder = 10,
        ExecReport = 11,
    };

}
