cmake_minimum_required(VERSION 3.16)
project(chip8_emulator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(CHIP8_BUILD_APP "Build the SDL2 emulator application" ON)
option(CHIP8_BUILD_TESTS "Build the CHIP-8 core test" OFF)

add_library(chip8_core
    src/Chip8.cpp
)
target_include_directories(chip8_core PUBLIC include)

if(MSVC)
    target_compile_options(chip8_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(chip8_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(CHIP8_BUILD_APP)
    find_package(SDL2 QUIET CONFIG)

    add_executable(chip8 src/main.cpp)
    target_link_libraries(chip8 PRIVATE chip8_core)

    if(TARGET SDL2::SDL2)
        target_link_libraries(chip8 PRIVATE SDL2::SDL2)
        if(TARGET SDL2::SDL2main)
            target_link_libraries(chip8 PRIVATE SDL2::SDL2main)
        endif()
    else()
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
        target_link_libraries(chip8 PRIVATE PkgConfig::SDL2)
    endif()

    if(MSVC)
        target_compile_options(chip8 PRIVATE /W4 /permissive-)
    else()
        target_compile_options(chip8 PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endif()

if(CHIP8_BUILD_TESTS)
    enable_testing()
    add_executable(chip8_core_test tests/core_test.cpp)
    target_link_libraries(chip8_core_test PRIVATE chip8_core)
    add_test(NAME chip8_core_test COMMAND chip8_core_test)
endif()
