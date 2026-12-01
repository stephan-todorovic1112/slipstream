add_executable(slipstream main.cpp)
target_link_libraries(
        slipstream
        PRIVATE
        slipstream_net
        slipstream_codec
        slipstream_options
        CLI11::CLI11
)
