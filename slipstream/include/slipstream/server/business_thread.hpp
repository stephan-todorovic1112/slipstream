#pragma once

#include "slipstream/server/thread_channels.hpp"
#include "slipstream/server/strategy.hpp"

namespace Slipstream::Server {

    int RunBusinessHandler(ThreadChannels& thread_channels, const Strategy& strategy);

}
