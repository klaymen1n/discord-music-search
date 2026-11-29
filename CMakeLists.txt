cmake_minimum_required(VERSION 3.15)
project(MusicBot)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(dpp REQUIRED)
find_package(OpenSSL REQUIRED)

add_executable(bot
    src/main.cpp
    src/soundcloudloader.cpp
)
target_include_directories(bot PRIVATE "${CMAKE_SOURCE_DIR}/libs")

target_compile_options(bot PRIVATE
    -O3
    -Wall
    -Wextra
    $<$<CXX_COMPILER_ID:Clang>:-flto=full>
    $<$<CXX_COMPILER_ID:GNU>:-flto=auto> #lto just for fun
)

target_link_options(bot PRIVATE
    $<$<CXX_COMPILER_ID:Clang>:-flto=full>
    $<$<CXX_COMPILER_ID:GNU>:-flto=auto>
)

target_link_libraries(bot PRIVATE dpp ssl crypto)
target_include_directories(bot PRIVATE ${dpp_INCLUDE_DIR})
