"""
Aurora build script.

Compiles all C++ sources in ./src against SDL2 (MSYS2 UCRT64 toolchain),
copies the required runtime DLLs next to the executable, and optionally
runs the resulting binary.

Usage:
    python build.py           # build only
    python build.py --run     # build and run
"""

import shutil
import subprocess
import sys
from pathlib import Path

# ---------------------------------------------------------------------------
# Configuration
# ---------------------------------------------------------------------------

ROOT = Path(__file__).resolve().parent
SRC_DIR = ROOT / "src"                 # engine source .cpp files live here
PROJECT_DIR = ROOT / "projects" / "brick_breakers"   # game sources live here
BUILD_DIR = ROOT / "build"          # compiled artifacts live here
OUTPUT = BUILD_DIR / "main.exe"

MSYS_ROOT = Path(r"C:\msys64\ucrt64")
CXX = MSYS_ROOT / "bin" / "g++.exe"
INCLUDE_DIR = MSYS_ROOT / "include"
LIB_DIR = MSYS_ROOT / "lib"

# Link order matters: mingw32 -> SDL2main -> SDL2 -> SDL2_image.
LINK_FLAGS = ["-lmingw32", "-lSDL2main", "-lSDL2", "-lSDL2_image"]

# DLLs that must sit next to the executable at runtime.
RUNTIME_DLLS = ["SDL2.dll", "SDL2_image.dll"]

def collect_sources() -> list[Path]:
    """Return every .cpp file inside ./src plus the game project, excluding ./src/build."""
    sources = sorted(
        p
        for base in (SRC_DIR, PROJECT_DIR)
        for p in base.rglob("*.cpp")
        if BUILD_DIR not in p.parents
    )
    if not sources:
        raise FileNotFoundError(f"No .cpp files found in {SRC_DIR} / {PROJECT_DIR}")
    return sources


def build() -> int:
    """Compile the project. Returns the process exit code."""
    if not CXX.exists():
        print(f"[error] Compiler not found: {CXX}")
        return 1

    BUILD_DIR.mkdir(parents=True, exist_ok=True)

    sources = collect_sources()

    print("[build] Sources:")
    for src in sources:
        print(f"        - {src.name}")

    command = [
        str(CXX),
        "-fdiagnostics-color=always",
        "-g",
        f"-I{INCLUDE_DIR}",
        f"-I{SRC_DIR}",         # <-- lets #include "render/IRenderer.h" work
        f"-I{PROJECT_DIR}",     # <-- lets #include "game.h" / "level1.h" work
        *map(str, sources),
        f"-L{LIB_DIR}",
        *LINK_FLAGS,
        "-o",
        str(OUTPUT),
    ]
    print("\n[build] Command:")
    print("        " + " ".join(command) + "\n")

    result = subprocess.run(command)
    if result.returncode != 0:
        print(f"\n[error] Build failed (exit code {result.returncode}).")
        return result.returncode

    # after success
    copy_runtime_dlls()
    print(f"\n[build] Success -> {OUTPUT}")
    return 0


def copy_runtime_dlls() -> None:
    """Copy the required runtime DLLs next to the executable."""
    for name in RUNTIME_DLLS:
        source = MSYS_ROOT / "bin" / name
        target = OUTPUT.parent / name
        if not source.exists():
            print(f"[warn] DLL not found, skipping: {source}")
            continue
        if target.exists() and target.stat().st_mtime >= source.stat().st_mtime:
            continue
        shutil.copy2(source, target)
        print(f"[build] Copied {name} -> {target.parent}")


def run() -> int:
    """Execute the built binary. Returns the process exit code."""
    if not OUTPUT.exists():
        print(f"[error] Executable not found: {OUTPUT}")
        return 1

    print(f"\n[run] {OUTPUT}\n")
    # Run from src/ so any relative asset paths resolve correctly.
    return subprocess.run([str(OUTPUT)], cwd=SRC_DIR).returncode


def main() -> int:
    should_run = "--run" in sys.argv[1:]

    build_code = build()
    if build_code != 0:
        return build_code

    if should_run:
        return run()
    return 0


if __name__ == "__main__":
    sys.exit(main())
