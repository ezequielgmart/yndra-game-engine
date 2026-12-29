cmake_minimum_required(VERSION 3.20)

# "C" must be enabled: SDL2_mixer's CMake config pulls in FluidSynth's static
# target, which calls find_dependency(OpenMP COMPONENTS C). FindOpenMP can only
# detect OpenMP_C if the C language is enabled; with CXX only it fails with
# "Could NOT find OpenMP (missing: OpenMP_C_FOUND C)".
project(YndraGameEngine LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# 1. Third-party libraries from MSYS2 -----------------------------------------
find_package(SDL2 CONFIG REQUIRED)
find_package(SDL2_image CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(SDL2_ttf REQUIRED)
find_package(SDL2_mixer REQUIRED)

# 2. Python embedding (pybind11) ----------------------------------------------
# IMPORTANT: force the mingw64 Python. The `py -3` / python.org install uses
# MSVC libraries that mingw g++ cannot link against.
set(Python3_ROOT_DIR "C:/msys64/mingw64" CACHE PATH "Force mingw64 Python root")
find_package(Python3 COMPONENTS Interpreter Development REQUIRED)

# Make pybind11 use CMake's modern FindPython3 instead of its legacy
# FindPythonLibsNew (which fails with "Python libraries not found" on mingw64).
# This MUST be set BEFORE FetchContent_MakeAvailable so pybind11 sees it during
# its own configuration.
set(PYBIND11_FINDPYTHON ON CACHE BOOL "Use FindPython3 in pybind11")

# Fetch pybind11 once; it is cached in the build directory afterwards.
include(FetchContent)
FetchContent_Declare(pybind11
    URL https://github.com/pybind/pybind11/archive/refs/tags/v2.13.6.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)   # silences the CMP0135 warning
FetchContent_MakeAvailable(pybind11)

# 3. Collect all .cpp files from the architecture ------------------------------
#    CONFIGURE_DEPENDS re-scans the tree on every build, so adding/removing a
#    .cpp is picked up automatically (no manual reconfigure required).
file(GLOB_RECURSE SDK_SOURCES  CONFIGURE_DEPENDS "aurora/sdk/**/*.cpp")
file(GLOB_RECURSE GAME_SOURCES CONFIGURE_DEPENDS "examples/brick_breakers/src/**/*.cpp")

# 4. Executable ----------------------------------------------------------------
add_executable(aurora
    examples/brick_breakers/main.cpp
    ${SDK_SOURCES}
    ${GAME_SOURCES}
)

# 5. Include directories -------------------------------------------------------
#    aurora/src is kept so render/ and input/ headers still resolve.
target_include_directories(aurora PRIVATE
    aurora/sdk
    aurora/src
    examples/brick_breakers
)

# 6. Link libraries ------------------------------------------------------------
target_link_libraries(aurora PRIVATE
    SDL2::SDL2main
    SDL2::SDL2
    SDL2_image::SDL2_image
    SDL2_ttf::SDL2_ttf
    nlohmann_json::nlohmann_json
    pybind11::embed
    Python3::Python
    SDL2_mixer::SDL2_mixer
)

# 7. Compiler flags + release macro -------------------------------------------
# -Wall/-Wextra/-Wpedantic for every build.
# -g ONLY for Debug; Release uses -O2 and no debug symbols.
# (CMake already defines -DNDEBUG for Release, so assert() is disabled there.)
target_compile_options(aurora PRIVATE
    $<$<CXX_COMPILER_ID:GNU>:-Wall -Wextra -Wpedantic>
    $<$<CONFIG:Debug>:-g>
    $<$<CONFIG:Release>:-O2>
)

# AURORA_RELEASE is defined ONLY for Release builds. Code uses it to strip
# debug-only paths (collider overlay, debug logs, escape toggle).
target_compile_definitions(aurora PRIVATE
    $<$<CONFIG:Release>:AURORA_RELEASE>
)

# 7b. Windows subsystem: NO console in Release --------------------------------
# WIN32_EXECUTABLE TRUE links the exe as a GUI-subsystem PE (MinGW adds
# -mwindows), so double-clicking it does NOT spawn a console window.
# In Debug we keep it FALSE (console app) so std::cout/printf stay visible.
set_target_properties(aurora PROPERTIES
    WIN32_EXECUTABLE $<IF:$<CONFIG:Release>,TRUE,FALSE>
)

# 8. Copy the DLLs next to the executable (needed on Windows) ------------------
add_custom_command(TARGET aurora POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        # Use the mingw64 bin dir: that is the toolchain CMake actually uses here.
        "C:/msys64/mingw64/bin/SDL2.dll"
        "C:/msys64/mingw64/bin/SDL2_image.dll"
        "C:/msys64/mingw64/bin/SDL2_mixer.dll"
        "C:/msys64/mingw64/bin/libpython3.14.dll"
        $<TARGET_FILE_DIR:aurora>
)