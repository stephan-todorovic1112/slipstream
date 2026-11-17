include(FetchContent)
FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.18.0.zip
)
FetchContent_MakeAvailable(googletest)

include(GoogleTest)

add_subdirectory(codec)
add_subdirectory(replay)
add_subdirectory(net)
