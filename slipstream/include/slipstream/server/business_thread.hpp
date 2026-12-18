#pragma once

#include "slipstream/server/thread_channels.hpp"
#include "slipstream/server/strategy.hpp"
#include "slipstream/server/session_stats.hpp"

namespace Slipstream::Server {

    int RunBusinessHandler(ThreadChannels& thread_channels, const Strategy& strategy, SessionStats& session_stats);

}
