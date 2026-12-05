add_executable(slipstream src/main.cpp src/network_thread.cpp src/business_thread.cpp)
target_include_directories(slipstream PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(
        slipstream
        PRIVATE
        slipstream_net
        slipstream_codec
        slipstream_concurrency
        slipstream_options
        CLI11::CLI11
)
