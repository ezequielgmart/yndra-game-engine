cmake_minimum_required(VERSION 3.20)
project(YndraGameEngine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(SDL2 CONFIG REQUIRED)

add_executable(aurora
    src/main.cpp
    src/gameloop/game.cpp
    src/game_state/game_state.cpp
    src/render/SDLRenderer.cpp
    src/input/SDLInput.cpp
    src/game_objs/game_obj_base/game_obj.cpp
    src/game_objs/player/player.cpp
    src/game_objs/ball/ball.cpp
    src/game_objs/brick/brick.cpp
    src/game_objs/collider/collider.cpp
    src/game_objs/collider/circle_collider.cpp
)

# Make `#include "render/...", "gameloop/...", etc.` resolve from src/
target_include_directories(aurora PRIVATE src)

target_link_libraries(aurora PRIVATE SDL2::SDL2main SDL2::SDL2)

target_compile_options(aurora PRIVATE
    $<$<CXX_COMPILER_ID:GNU>:-Wall -Wextra -Wpedantic>
)