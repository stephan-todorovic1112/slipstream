#pragma once

#include <cstdint>
#include <expected>
#include <string>

#include "slipstream/server/strategy.hpp"

namespace Slipstream::Server {

    enum class Transport : std::uint8_t { Tcp };

    struct Config {
        Strategy strategy;
        std::string md_host;
        std::uint16_t md_port{};
        std::string oe_host;
        std::uint16_t oe_port{};
        Transport transport{Transport::Tcp};
    };

    std::expected<Config, int> ParseCLI(int argc, char* argv[]);

}
