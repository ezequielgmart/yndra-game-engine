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

import shutil
import subprocess
import sys
from pathlib import Path
import pack_release

# ---------------------------------------------------------------------------
# Configuration
# ---------------------------------------------------------------------------
ROOT = Path(__file__).resolve().parent
CMAKE = "cmake"  # Assumes cmake is on PATH.

# Preset names must match CMakePresets.json's configurePresets/buildPresets.
PRESET = {
    "debug":   {"configure": "debug",   "build": "debug",   "binary_dir": "build", "exe": "aurora.exe"},
    "release": {"configure": "release", "build": "release", "binary_dir": "dist",  "exe": "aurora.exe"},
}

# Game data folders copied next to the Release exe so dist/ is self-contained.
# They come from the sample game and land in dist/<name>/ (config, levels, assets).
STAGE_SOURCE = ROOT / "examples" / "brick_breakers"
STAGE_FOLDERS = ("config", "levels", "assets")

# Files/folders never copied: caches and engine-generated indices (they are
# rewritten by ResourcesManager::scanAssets() on every startup).
_IGNORED_NAMES = {
    "__pycache__",
    "assets_index.json",
    "scripts_index.json",
    "prefabs_index.json",
}

# DLLs that MUST be present in dist/ for the Release exe to start on a clean
# Windows machine. Validated after packing; failure aborts the build.
REQUIRED_RELEASE_FILES = (
    "aurora.exe",
    "SDL2.dll",
    "SDL2_image.dll",
    "SDL2_mixer.dll",
    "SDL2_ttf.dll",
    "libpython3.14.dll",
)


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


def _ignore_unwanted(directory, names):
    """shutil.copytree ignore hook: drop caches, .pyc and generated indices."""
    ignored = set()
    for name in names:
        if name in _IGNORED_NAMES or name.endswith(".pyc"):
            ignored.add(name)
    return ignored


def stage_data(preset_name: str) -> int:
    """Copy the game data (config/levels/assets) next to the Release exe.

    Only Release needs it: dist/ must run without the source tree. Debug keeps
    using the repo layout. Files are always overwritten so edits show up.
    """
    info = PRESET[preset_name]
    if preset_name != "release":
        return 0

    dest_root = ROOT / info["binary_dir"]
    for folder in STAGE_FOLDERS:
        src = STAGE_SOURCE / folder
        dst = dest_root / folder
        if not src.exists():
            print(f"[stage] Skipping missing source folder: {src}")
            continue

        # Remove the previous copy so deleted files do not linger, then copy.
        if dst.exists():
            shutil.rmtree(dst)
        shutil.copytree(src, dst, ignore=_ignore_unwanted)
        print(f"[stage] Copied {folder}/ -> {dst}")

    return 0


def verify_portable(preset_name: str) -> int:
    """Verify that dist/ has the mandatory files to run on a clean Windows box.

    This is a *cheap* check (file existence only). The real proof is running
    dist/aurora.exe on a VM with no MSYS2 and no Python installed.
    """
    if preset_name != "release":
        return 0

    dist_dir = ROOT / PRESET[preset_name]["binary_dir"]
    missing = [name for name in REQUIRED_RELEASE_FILES if not (dist_dir / name).exists()]
    if missing:
        print("[error] dist/ is not portable, missing: " + ", ".join(missing))
        return 1

    # Python stdlib must be bundled under dist/python/lib/python3.14.
    stdlib = dist_dir / "python" / "lib" / "python3.14" / "os.py"
    if not stdlib.exists():
        print(f"[error] dist/ is not portable, Python stdlib missing: {stdlib}")
        return 1

    print(f"[verify] dist/ contains all {len(REQUIRED_RELEASE_FILES)} required files + Python stdlib.")
    return 0


def run(preset_name: str) -> int:
    """Run the game in the CURRENT console."""
    info = PRESET[preset_name]

    build_dir = ROOT / info["binary_dir"]
    executable = build_dir / info["exe"]

    if not executable.exists():
        print(f"[error] Executable not found: {executable}")
        return 1

    print("\n[run] Launching the game...\n")
    # cwd is the binary dir so the dev fallback in WinRuntime.cpp resolves.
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
        # Release only: stage game data next to the exe.
        if stage_data(preset_name) != 0:
            return 1
        # Release only: gather the DLL dependencies (ldd) into dist/ and
        # verify the result is portable before declaring success.
        if preset_name == "release":
            exe = ROOT / PRESET[preset_name]["binary_dir"] / PRESET[preset_name]["exe"]
            if pack_release.pack(exe) != 0:
                return 1
            if verify_portable(preset_name) != 0:
                return 1
    # --run: launch the built executable (in current console).
    if do_run:
        return run(preset_name)

    return 0


if __name__ == "__main__":
    sys.exit(main())