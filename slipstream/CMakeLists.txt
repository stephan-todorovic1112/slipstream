add_executable(slipstream src/main.cpp src/network_thread.cpp src/business_thread.cpp src/config.cpp)

add_library(slipstream_server INTERFACE)
target_include_directories(slipstream_server INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(slipstream_server INTERFACE slipstream_codec)

target_link_libraries(
        slipstream
        PRIVATE
        slipstream_net
        slipstream_codec
        slipstream_concurrency
        slipstream_server
        slipstream_options
        CLI11::CLI11
)
