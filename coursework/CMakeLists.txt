
cmake_minimum_required(VERSION 3.20)

project(kursach C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

add_compile_options(
        -Wall
        -Wextra
        -Wpedantic
)

include_directories(include)


add_executable(test_first_fit
        tests/test_allocators.c
        src/first_fit.c
        src/memory.c
)

add_executable(test_buddy
        tests/test_buddy.c
        src/buddy.c
        src/memory.c
)


target_compile_definitions(test_first_fit PRIVATE
        _DEFAULT_SOURCE
        _POSIX_C_SOURCE=200809L
)

target_compile_definitions(test_buddy PRIVATE
        _DEFAULT_SOURCE
        _POSIX_C_SOURCE=200809L
)


add_executable(allocator_benchmark
        src/benchmark.c
        src/first_fit.c
        src/buddy.c
        src/memory.c
)

target_compile_definitions(allocator_benchmark PRIVATE
        _DEFAULT_SOURCE
        _POSIX_C_SOURCE=200809L
)
add_executable(game_server
        game/src/server.c
        game/src/game.c
)

target_include_directories(game_server PRIVATE
        game/include
)

target_link_libraries(game_server PRIVATE
        pthread
        rt
)

add_executable(game_client
        game/src/client.c
)

target_include_directories(game_client PRIVATE
        game/include
)

target_link_libraries(game_client PRIVATE
        pthread
        rt
)
