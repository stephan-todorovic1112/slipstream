add_library(slipstream_codec src/decoder.cpp src/fixed_point.cpp)
target_include_directories(slipstream_codec PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(slipstream_codec PRIVATE slipstream_options)
