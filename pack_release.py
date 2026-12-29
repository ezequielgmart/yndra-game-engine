"""
Release DLL packer for the Aurora engine.

Runs `ldd` on the Release executable (through the MSYS2 mingw64 environment),
collects every non-system DLL it depends on (direct + transitive) and copies
them next to the executable in `dist/`. Also writes a manifest listing what
was copied.

Why a separate script: `ldd` is an MSYS2 tool and must run under bash with the
mingw64 PATH in front. Doing that from Python (subprocess) is far more
maintainable than trying to shoehorn it into the CMake POST_BUILD step.

Usage:
    python pack_release.py                 # packs dist/game.exe
    python pack_release.py --exe dist/game.exe
"""

import argparse
import re
import shutil
import subprocess
import sys
from pathlib import Path

# ---------------------------------------------------------------------------
# Configuration
# ---------------------------------------------------------------------------
ROOT = Path(__file__).resolve().parent

# MSYS2 locations. These are the default install path on this machine; the
# script only *reads* from them (no hard-coded path ends up in the shipped game,
# because the DLLs are copied out of them into dist/).
MSYS2_ROOT = Path("C:/msys64")
MSYS2_BASH = MSYS2_ROOT / "usr" / "bin" / "bash.exe"
MINGW64_BIN = MSYS2_ROOT / "mingw64" / "bin"          # Windows-path view
MINGW64_BIN_MSYS = "/mingw64/bin"                      # MSYS-path view

# An `ldd` line looks like:  "libpng16-16.dll => /mingw64/bin/libpng16-16.dll (0x...)"
# We capture the resolved MSYS path (the part after "=>").
_LDD_LINE = re.compile(r"^\s*(\S+)\s*=>\s*(\S+)\s+\(0x[0-9a-fA-F]+\)\s*$")

# ---------------------------------------------------------------------------
# Python stdlib packaging
# ---------------------------------------------------------------------------
# The embedded interpreter (libpython3.14.dll) needs its standard library at
# runtime. On the dev machine that comes from MSYS2 (C:/msys64/mingw64/lib/
# python3.14). To make dist/ self-contained, we copy it to <exeDir>/python,
# which is exactly the location ensurePythonHome() (python_engine.cpp) looks
# for before falling back to the dev path.
PYTHON_STDLIB_SRC = MSYS2_ROOT / "mingw64" / "lib" / "python3.14"
PYTHON_STDLIB_DEST = "python"          # <exeDir>/python

# Stdlib sub-folders that the game never imports; skipped to keep dist/ small.
_STDLIB_SKIP_DIRS = {
    "test", "idlelib", "tkinter", "turtledemo", "venv", "ensurepip",
    "pydoc_data", "lib2to3", "__pycache__",
}


def _ignore_stdlib(directory, names):
    """copytree ignore hook for the Python stdlib: drop tests, caches, tkinter."""
    ignored = set()
    for name in names:
        if name in _STDLIB_SKIP_DIRS or name in ("site-packages",):
            ignored.add(name)
        elif name.endswith(".pyc"):
            ignored.add(name)
    return ignored


def pack_python_stdlib(dest_dir: Path) -> int:
    """Copy the Python standard library next to the exe (as <exeDir>/python).

    Layout produced:
        <dist>/python/lib/python3.14/...   (stdlib modules + lib-dynload/*.pyd)

    ensurePythonHome() sets PYTHONHOME to <exeDir>/python, and the embedded
    interpreter then finds lib/python3.14 inside it.
    """
    if not PYTHON_STDLIB_SRC.is_dir():
        print(f"[pack] WARNING: Python stdlib not found at {PYTHON_STDLIB_SRC}; "
              "dist/ will need an external PYTHONHOME.")
        return 0

    # Target mirrors the MSYS2 layout the interpreter expects: lib/python3.14.
    dst = dest_dir / PYTHON_STDLIB_DEST / "lib" / "python3.14"

    # Always rebuild so stale modules do not linger after a Python upgrade.
    if dst.exists():
        shutil.rmtree(dst)
    dst.parent.mkdir(parents=True, exist_ok=True)

    shutil.copytree(PYTHON_STDLIB_SRC, dst, ignore=_ignore_stdlib)

    # Quick sanity check: the interpreter cannot start without os.py/encodings.
    if not (dst / "os.py").exists() or not (dst / "encodings").is_dir():
        print("[error] Python stdlib copy looks incomplete (os.py/encodings missing).")
        return 1

    print(f"[pack] Python stdlib copied -> {dst}")
    return 0

def run_ldd(exe_path: Path) -> str:
    """Run ldd on exe_path under MSYS2 bash with mingw64 first in PATH."""
    # Convert the Windows path to an MSYS path (/c/Users/...).
    msys_exe = "/" + exe_path.as_posix().replace(":", "", 1)
    msys_exe = msys_exe.replace("//", "/") if msys_exe.startswith("/") else msys_exe

    # Build the command exactly as we would type it in the MINGW64 shell.
    cmd = f'PATH={MINGW64_BIN_MSYS}:$PATH ldd "{msys_exe}"'

    result = subprocess.run(
        [str(MSYS2_BASH), "-lc", cmd],
        capture_output=True,
        text=True,
    )
    if result.returncode != 0 and not result.stdout:
        raise RuntimeError(
            f"ldd failed (exit {result.returncode}).\n"
            f"stderr:\n{result.stderr}".strip()
        )
    return result.stdout


def parse_ldd(output: str) -> tuple[list[str], list[str]]:
    """Split ldd output into (mingw64 dlls to copy, missing dlls)."""
    to_copy: list[str] = []
    missing: list[str] = []

    for line in output.splitlines():
        m = _LDD_LINE.match(line)
        if not m:
            # Handles the "not found" form: "SDL2_ttf.dll => not found"
            if "=> not found" in line:
                missing.append(line.split()[0])
            continue

        dll_name, resolved = m.group(1), m.group(2)

        # Only copy DLLs provided by the toolchain (mingw64). Anything from
        # C:/Windows (system DLLs) is present on every Windows machine.
        if resolved.startswith(MINGW64_BIN_MSYS + "/"):
            to_copy.append(dll_name)

    return sorted(set(to_copy)), missing


def copy_dlls(dll_names: list[str], dest_dir: Path) -> list[str]:
    """Copy each named DLL from mingw64/bin into dest_dir. Returns copied names."""
    copied: list[str] = []
    for name in dll_names:
        src = MINGW64_BIN / name
        dst = dest_dir / name
        if not src.exists():
            print(f"[pack] WARNING: {src} does not exist; skipped.")
            continue
        if dst.exists() and dst.stat().st_size == src.stat().st_size:
            continue  # already copied, same size -> skip silently
        shutil.copy2(src, dst)
        copied.append(name)
    return copied


def write_manifest(dest_dir: Path, dll_names: list[str], missing: list[str]) -> None:
    """Write dist/dlls_manifest.txt documenting the packed runtime DLLs."""
    lines = [
        "Aurora release runtime DLLs",
        "============================",
        "",
        "Copied from MSYS2 mingw64 into this folder by pack_release.py,",
        "based on `ldd` output for the executable. System DLLs "
        "(C:\\Windows\\*) are not listed: every Windows machine provides them.",
        "",
        f"Total packed DLLs: {len(dll_names)}",
        "",
        "Packed DLLs (direct + transitive):",
    ]
    for name in dll_names:
        lines.append(f"  - {name}")
    if missing:
        lines += ["", "Unresolved dependencies (ldd reported 'not found'):"]
        for name in missing:
            lines.append(f"  - {name}")

    # Python stdlib bundling status.
    stdlib_os = dest_dir / PYTHON_STDLIB_DEST / "lib" / "python3.14" / "os.py"
    lines += [
        "",
        "Python stdlib:",
        f"  - {'bundled at ' + PYTHON_STDLIB_DEST + '/lib/python3.14' if stdlib_os.exists() else 'NOT bundled (needs external PYTHONHOME)'}",
    ]
    lines.append("")

    manifest_path = dest_dir / "dlls_manifest.txt"
    manifest_path.write_text("\n".join(lines), encoding="utf-8")
    print(f"[pack] Manifest written -> {manifest_path}")


def pack(exe_path: Path) -> int:
    """Copy every mingw64 dependency of exe_path into its own folder."""
    if not exe_path.exists():
        print(f"[error] Executable not found: {exe_path}")
        return 1

    dest_dir = exe_path.parent

    try:
        output = run_ldd(exe_path)
    except (RuntimeError, FileNotFoundError) as exc:
        print(f"[error] {exc}")
        return 1

    to_copy, missing = parse_ldd(output)

    if missing:
        print("[pack] WARNING: unresolved dependencies (ldd 'not found'):")
        for name in missing:
            print(f"       - {name}")

    copied = copy_dlls(to_copy, dest_dir)

    print(f"[pack] Dependencies found in mingw64: {len(to_copy)}")
    print(f"[pack] Newly copied to {dest_dir}: {len(copied)}")
    if copied:
        for name in copied:
            print(f"       + {name}")

    write_manifest(dest_dir, to_copy, missing)


    # Also bundle the Python stdlib so dist/ runs with no external Python.
    if pack_python_stdlib(dest_dir) != 0:
        return 1

    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Pack release DLL dependencies.")
    parser.add_argument(
        "--exe",
        default=str(ROOT / "dist" / "game.exe"),
        help="Path to the Release executable (default: dist/game.exe).",
    )
    args = parser.parse_args()
    return pack(Path(args.exe).resolve())


if __name__ == "__main__":
    sys.exit(main())