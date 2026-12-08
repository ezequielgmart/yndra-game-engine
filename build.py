"""
Aurora build script (CMake Wrapper).

This script automates the workflow:
1. Configure CMake (only if necessary).
2. Compile using CMake (incremental build).
3. Run the game (if the --run flag is passed).

Usage:
    python build.py           # Build only
    python build.py --run     # Build and run
"""

import subprocess
import sys
from pathlib import Path

# ---------------------------------------------------------------------------
# Configuration
# ---------------------------------------------------------------------------
ROOT = Path(__file__).resolve().parent
BUILD_DIR = ROOT / "build"
EXECUTABLE = BUILD_DIR / "aurora.exe"  # Must match the CMake target name
CMAKE = "cmake"                        # Assumes cmake is on PATH


def configure():
    """Configure the project with CMake (only when needed)."""
    # Skip if the cache already exists. CONFIGURE_DEPENDS in CMakeLists.txt
    # is what lets `cmake --build` pick up newly created .cpp files.
    if (BUILD_DIR / "CMakeCache.txt").exists():
        return 0

    print("[cmake] Configuring the project...")
    cmd = [CMAKE, "-S", str(ROOT), "-B", str(BUILD_DIR), "-G", "Ninja"]

    result = subprocess.run(cmd)
    if result.returncode != 0:
        print("[error] CMake configuration failed.")
    return result.returncode


def build():
    """Build the project incrementally."""
    print("[cmake] Building...")
    cmd = [CMAKE, "--build", str(BUILD_DIR)]

    result = subprocess.run(cmd)
    if result.returncode == 0:
        print(f"\n[build] Success -> {EXECUTABLE}")
    else:
        print(f"\n[error] Build failed.")
    return result.returncode


def run():
    """Run the game in the CURRENT console (no new window)."""
    if not EXECUTABLE.exists():
        print(f"[error] Executable not found: {EXECUTABLE}")
        return 1

    print(f"\n[run] Launching the game...\n")
    # subprocess.run with cwd runs the game in this same terminal,
    # so its stdout (std::cout, [main] ...) is visible HERE.
    return subprocess.run([str(EXECUTABLE)], cwd=BUILD_DIR).returncode


def main():
    should_run = "--run" in sys.argv[1:]

    # 1. Configure (fast if already configured)
    if configure() != 0:
        return 1

    # 2. Build
    if build() != 0:
        return 1

    # 3. Run if requested
    if should_run:
        return run()

    return 0


if __name__ == "__main__":
    sys.exit(main())