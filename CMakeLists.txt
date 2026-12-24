cmake_minimum_required(VERSION 3.28)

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

set(SLIPSTREAM_SANITIZER "asan" CACHE STRING "Sanitizer for Debug builds: none, asan, tsan")
set_property(CACHE SLIPSTREAM_SANITIZER PROPERTY STRINGS none asan tsan)

if(SLIPSTREAM_SANITIZER STREQUAL "asan")
    set(SLIPSTREAM_SAN_COMPILE -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer)
    set(SLIPSTREAM_SAN_LINK    -fsanitize=address,undefined)
elseif(SLIPSTREAM_SANITIZER STREQUAL "tsan")
    set(SLIPSTREAM_SAN_COMPILE -fsanitize=thread -fno-omit-frame-pointer)
    set(SLIPSTREAM_SAN_LINK    -fsanitize=thread)
elseif(SLIPSTREAM_SANITIZER STREQUAL "none")
    set(SLIPSTREAM_SAN_COMPILE "")
    set(SLIPSTREAM_SAN_LINK    "")
else()
    message(FATAL_ERROR "SLIPSTREAM_SANITIZER must be none, asan or tsan (got '${SLIPSTREAM_SANITIZER}')")
endif()
message(STATUS "slipstream sanitizer (Debug): ${SLIPSTREAM_SANITIZER}")

add_library(slipstream_options INTERFACE)
target_compile_options(slipstream_options INTERFACE
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror
        "$<$<CONFIG:Debug>:${SLIPSTREAM_SAN_COMPILE}>"
)
target_link_options(slipstream_options INTERFACE
        "$<$<CONFIG:Debug>:${SLIPSTREAM_SAN_LINK}>"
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


