cmake_minimum_required(VERSION 3.20)
project(chip8_emulator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(chip8
    src/main.cpp
    src/Chip8.cpp
    src/PlatformSDL.cpp
)

find_package(SDL2 REQUIRED)
target_link_libraries(chip8 PRIVATE SDL2::SDL2)