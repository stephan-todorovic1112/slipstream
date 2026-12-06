include(FetchContent)
FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.18.0.zip
)
FetchContent_MakeAvailable(googletest)

include(GoogleTest)

add_library(test_helpers INTERFACE)
target_include_directories(test_helpers INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/shared)

add_subdirectory(codec)
add_subdirectory(replay)
add_subdirectory(net)
add_subdirectory(concurrency)
add_subdirectory(server)
