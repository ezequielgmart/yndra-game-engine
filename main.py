"""
Aurora build script (CMake wrapper) with Debug/Release presets.

Workflow:
1. Configure CMake with a preset (only if necessary).
2. Compile incrementally.
3. Run the game (if --run is passed).

Usage:
    python main.py --build                 # Build Release (default)
    python main.py --build --release       # Build Release explicitly
    python main.py --build --debug         # Build Debug
    python main.py --build --run           # Build Release and run it
    python main.py --run --release         # Run the existing Release exe

Release builds use the GUI subsystem (WIN32_EXECUTABLE), so double-clicking
the exe does NOT open a console window. Debug builds stay console apps.
"""

import subprocess
import sys
from pathlib import Path

# ---------------------------------------------------------------------------
# Configuration
# ---------------------------------------------------------------------------
ROOT = Path(__file__).resolve().parent
CMAKE = "cmake"  # Assumes cmake is on PATH.

# Preset names must match aurora/CMakePresets.json's configurePresets/buildPresets.
PRESET = {
    "debug":   {"configure": "debug",   "build": "debug",   "binary_dir": "build", "exe": "aurora.exe"},
    "release": {"configure": "release", "build": "release", "binary_dir": "dist",  "exe": "game.exe"},
}

def configure(preset_name: str) -> int:
    """Configure the project with CMake only if the cache does not exist yet."""
    info = PRESET[preset_name]
    build_dir = ROOT / info["binary_dir"]

    # Skip if already configured. CONFIGURE_DEPENDS in CMakeLists.txt lets
    # `cmake --build` pick up newly created .cpp files without a reconfigure.
    if (build_dir / "CMakeCache.txt").exists():
        return 0

    print(f"[cmake] Configuring preset '{info['configure']}'...")
    # --preset uses the binaryDir and CMAKE_BUILD_TYPE from CMakePresets.json.
    result = subprocess.run([CMAKE, "--preset", info["configure"]], cwd=ROOT)
    if result.returncode != 0:
        print("[error] CMake configuration failed.")
    return result.returncode


def build(preset_name: str) -> int:
    """Build the project incrementally using the build preset."""
    info = PRESET[preset_name]
    executable = ROOT / info["binary_dir"] / info["exe"]

    print(f"[cmake] Building preset '{info['build']}'...")
    result = subprocess.run([CMAKE, "--build", "--preset", info["build"]], cwd=ROOT)
    if result.returncode == 0:
        print(f"\n[build] Success -> {executable}")
    else:
        print("\n[error] Build failed.")
    return result.returncode


def run(preset_name: str) -> int:
    """Run the game in the CURRENT console."""
    info = PRESET[preset_name]
    build_dir = ROOT / info["binary_dir"]
    executable = build_dir / info["exe"]

    if not executable.exists():
        print(f"[error] Executable not found: {executable}")
        return 1

    print("\n[run] Launching the game...\n")
    # cwd is the build dir so relative paths (../examples/...) resolve as usual.
    return subprocess.run([str(executable)], cwd=build_dir).returncode


def parse_args(argv: list[str]) -> tuple[bool, bool, str]:
    """Return (do_build, do_run, preset_name) based on CLI flags."""
    do_build = "--build" in argv
    do_run = "--run" in argv

    # Default to Release (the MVP target). --debug opts into the debug build.
    preset_name = "release"
    if "--debug" in argv:
        preset_name = "debug"
    elif "--release" in argv:
        preset_name = "release"

    return do_build, do_run, preset_name


def main() -> int:
    do_build, do_run, preset_name = parse_args(sys.argv[1:])

    # No flags: show usage instead of silently doing nothing.
    if not do_build and not do_run:
        print(__doc__)
        return 1

    # --build: configure (if needed) + compile.
    if do_build:
        if configure(preset_name) != 0:
            return 1
        if build(preset_name) != 0:
            return 1

    # --run: launch the built executable (in current console).
    if do_run:
        return run(preset_name)

    return 0


if __name__ == "__main__":
    sys.exit(main())