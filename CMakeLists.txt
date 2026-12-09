cmake_minimum_required(VERSION 3.20)
project(YndraGameEngine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 1. Find SDL2 and SDL2_image (install via MSYS2)
find_package(SDL2 CONFIG REQUIRED)
find_package(SDL2_image CONFIG REQUIRED)

find_package(nlohmann_json CONFIG REQUIRED)   

# 2. Collect all .cpp files from the new architecture.
#    CONFIGURE_DEPENDS re-scans the tree on every build, so adding/removing a
#    .cpp is picked up automatically — no manual reconfigure required.
file(GLOB_RECURSE SDK_SOURCES  CONFIGURE_DEPENDS "aurora/sdk/**/*.cpp")
file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS "examples/brick_breakers/src/**/*.cpp")

# 3. Create the executable
add_executable(aurora
    examples/brick_breakers/main.cpp
    ${SDK_SOURCES}
    ${GAME_SOURCES}
)

# 4. Include directories
#    aurora/src is kept so render/ and input/ headers still resolve.
target_include_directories(aurora PRIVATE
    aurora/sdk
    aurora/src
    examples/brick_breakers
)

# 5. Link libraries
target_link_libraries(aurora PRIVATE
    SDL2::SDL2main
    SDL2::SDL2
    SDL2_image::SDL2_image
    nlohmann_json::nlohmann_json   
)

# 6. Compiler flags
target_compile_options(aurora PRIVATE
    $<$<CXX_COMPILER_ID:GNU>:-Wall -Wextra -Wpedantic -g>
)

# 7. Copy the DLLs next to the executable (needed on Windows)
add_custom_command(TARGET aurora POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "C:/msys64/ucrt64/bin/SDL2.dll"
        "C:/msys64/ucrt64/bin/SDL2_image.dll"
        $<TARGET_FILE_DIR:aurora>
)