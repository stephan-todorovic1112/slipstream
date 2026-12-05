cmake_minimum_required(VERSION 4.2)

project(slipstream LANGUAGES CXX)

include(FetchContent)
FetchContent_Declare(
        CLI11
        GIT_REPOSITORY https://github.com/CLIUtils/CLI11.git
        GIT_TAG        v2.5.0
        GIT_SHALLOW    TRUE
        SYSTEM
)
FetchContent_MakeAvailable(CLI11)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(slipstream_options INTERFACE)
target_compile_options(slipstream_options INTERFACE
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror
        $<$<CONFIG:Debug>:-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer>
)
target_link_options(slipstream_options INTERFACE
        $<$<CONFIG:Debug>:-fsanitize=address,undefined>
)

enable_testing()

add_subdirectory(slipstream_codec)
add_subdirectory(slipstream_replay)
add_subdirectory(slipstream_net)
add_subdirectory(slipstream_concurrency)
add_subdirectory(tests)
add_subdirectory(oe_client)
add_subdirectory(md_client)
add_subdirectory(slipstream)


