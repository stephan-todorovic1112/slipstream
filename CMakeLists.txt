cmake_minimum_required(VERSION 4.2)

project(slipstream LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

enable_testing()

add_subdirectory(slipstream_codec)
add_subdirectory(codec_tests)
#add_subdirectory(oe_client)
add_subdirectory(md_client)
#add_subdirectory(slipstream)


