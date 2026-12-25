add_executable(slipstream
        src/main.cpp
        src/network_thread.cpp
        src/business_thread.cpp
        src/config.cpp
)

add_library(slipstream_server STATIC src/decision_engine.cpp src/session_stats.cpp src/execution_report.cpp)
target_include_directories(slipstream_server PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(slipstream_server PUBLIC slipstream_codec slipstream_net)
target_link_libraries(slipstream_server PRIVATE slipstream_options)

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
