#include <CLI/CLI.hpp>

#include <cstdint>
#include <filesystem>
#include <string>

#include "md_client.hpp"

int main(int argc, char* argv[]) {

    CLI::App app{"Market Data Client Application"};

    std::string host;
    std::uint16_t port{};
    std::filesystem::path csv_path;

    app.add_option("--host", host, "Host IP address")->required();
    app.add_option("--port", port, "Port number")->required()->check(CLI::Range(1, 65535));
    app.add_option("--csv_path", csv_path, "Path to CSV data file")->required()->check(CLI::ExistingFile);

    CLI11_PARSE(app, argc, argv);

    return MdClient::Run(host, port, csv_path);

}
