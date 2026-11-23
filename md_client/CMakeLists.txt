add_executable(md_client main.cpp)
target_link_libraries(
        md_client
        PRIVATE
        slipstream_net
        slipstream_replay
        slipstream_codec
        slipstream_options
        CLI11::CLI11
)
