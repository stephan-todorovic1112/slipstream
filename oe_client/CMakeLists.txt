add_executable(oe_client main.cpp)
target_link_libraries(
        oe_client
        PRIVATE
        slipstream_net
        slipstream_replay
        slipstream_codec
        slipstream_concurrency
        slipstream_options
        CLI11::CLI11
)
