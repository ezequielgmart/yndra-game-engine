"""
Interactive export script for an Aurora engine game.

Place this file inside a game folder (e.g. examples/brick_breakers/export.py).
It will:

  1. Ask the user for an output folder (a parent location) and a game name.
  2. CREATE a folder named after the game inside the chosen location, e.g.
     <chosen>/block breakers/ , and copy everything INTO that folder.
  3. Locate the Windows runtime template (`templates/runtime/Win32`) by walking
     up from this script's location until the repo root is found.
  4. Copy the whole runtime template into that game folder, skipping build-only
     junk (`_deps`, `__pycache__`, `*.pyc`).
  5. Rename `aurora.exe` to `<name>.exe` inside the exported copy.
  6. Copy the game's data folders (`assets/`, `config/`, `levels/`) from the
     folder containing this script into the game folder.
  7. Print a success message and do a basic sanity check.

If the game folder already exists, it is removed and replaced (no prompt).
The parent folder the user types is never deleted.

Usage:
    python export.py
"""

import shutil
import sys
from pathlib import Path

# ---------------------------------------------------------------------------
# Configuration
# ---------------------------------------------------------------------------

# The script lives inside the game folder; that folder is the data source.
GAME_DIR = Path(__file__).resolve().parent

# Template folder we look for while walking up the directory tree.
RUNTIME_TEMPLATE_REL = Path("templates") / "runtime" / "Win32"

# The original executable inside the runtime template.
ORIGINAL_EXE_NAME = "aurora.exe"

# Game data folders to copy (matched case-insensitively).
DATA_FOLDERS = ("assets", "config", "levels")

# Names never copied from the runtime template (build artifacts / CMake deps).
IGNORED_NAMES = {"_deps", "__pycache__"}

# File extensions never copied (Python bytecode caches).
IGNORED_SUFFIXES = {".pyc"}


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------

def find_runtime_template(start: Path) -> Path:
    """Walk up from `start` until `templates/runtime/Win32` is found."""
    current = start.resolve()
    while True:
        candidate = current / RUNTIME_TEMPLATE_REL
        if candidate.is_dir():
            return candidate
        parent = current.parent
        if parent == current:
            raise FileNotFoundError(
                f"Could not find '{RUNTIME_TEMPLATE_REL}' in any parent of: {start}"
            )
        current = parent


def find_data_folder(game_dir: Path, wanted: str) -> Path | None:
    """Return the folder in `game_dir` matching `wanted`, case-insensitively."""
    for child in game_dir.iterdir():
        if child.is_dir() and child.name.lower() == wanted.lower():
            return child
    return None


def ignore_runtime_junk(directory: str, names: list[str]) -> set[str]:
    """shutil.copytree ignore hook: drop build-only folders and bytecode."""
    ignored = set()
    for name in names:
        if name in IGNORED_NAMES or Path(name).suffix in IGNORED_SUFFIXES:
            ignored.add(name)
    return ignored


def prepare_game_folder(game_folder: Path) -> None:
    """Create the game folder, or clean and replace it if it already exists.

    Only `game_folder` itself is deleted; the parent folder the user typed
    (e.g. Desktop) is never touched.
    """
    parent = game_folder.parent
    if not parent.exists():
        raise FileNotFoundError(f"Parent folder does not exist: {parent}")
    if not parent.is_dir():
        raise NotADirectoryError(f"Parent is not a folder: {parent}")

    if game_folder.exists():
        if game_folder.is_dir():
            shutil.rmtree(game_folder)
        else:
            game_folder.unlink()
    game_folder.mkdir(parents=True, exist_ok=True)


# ---------------------------------------------------------------------------
# Core workflow
# ---------------------------------------------------------------------------

def export_game(game_folder: Path, game_name: str) -> int:
    """Perform the export into `game_folder`. Returns 0 on success."""

    # 1) Locate the runtime template and validate the game name.
    try:
        template_dir = find_runtime_template(GAME_DIR)
    except FileNotFoundError as exc:
        print(f"[error] {exc}")
        return 1

    game_name = game_name.strip()
    if game_name.lower().endswith(".exe"):
        game_name = game_name[:-4]
    if not game_name:
        print("[error] The game name cannot be empty.")
        return 1

    # 2) Create the game folder (clean + replace if it existed).
    try:
        prepare_game_folder(game_folder)
    except OSError as exc:
        print(f"[error] Could not prepare game folder {game_folder}: {exc}")
        return 1

    print(f"[export] Template:     {template_dir}")
    print(f"[export] Game folder:  {game_folder}")

    # 3) Copy the runtime template contents INTO the game folder.
    for item in template_dir.iterdir():
        if item.name in IGNORED_NAMES or item.suffix in IGNORED_SUFFIXES:
            continue
        dst = game_folder / item.name
        if item.is_dir():
            shutil.copytree(item, dst, ignore=ignore_runtime_junk)
        else:
            shutil.copy2(item, dst)
    print("[export] Runtime template copied.")

    # 4) Rename aurora.exe -> <game_name>.exe inside the game folder.
    old_exe = game_folder / ORIGINAL_EXE_NAME
    new_exe = game_folder / f"{game_name}.exe"
    if not old_exe.exists():
        print(f"[error] '{ORIGINAL_EXE_NAME}' not found in the template copy: {old_exe}")
        return 1
    old_exe.rename(new_exe)
    print(f"[export] Renamed '{ORIGINAL_EXE_NAME}' -> '{new_exe.name}'.")

    # 5) Copy the game's data folders (assets, config, levels) from GAME_DIR.
    copied_any = False
    for wanted in DATA_FOLDERS:
        src = find_data_folder(GAME_DIR, wanted)
        if src is None:
            print(f"[export] WARNING: no '{wanted}' folder in {GAME_DIR}; skipped.")
            continue
        dst = game_folder / src.name  # keep the real folder name
        shutil.copytree(src, dst, ignore=ignore_runtime_junk)
        print(f"[export] Copied '{src.name}/' -> {dst}")
        copied_any = True

    if not copied_any:
        print("[export] WARNING: no game data folders (assets/config/levels) were copied.")

    # 6) Sanity check: the renamed executable must exist.
    if not new_exe.exists():
        print(f"[error] Export finished but '{new_exe.name}' is missing.")
        return 1

    print("")
    print(f"[export] SUCCESS: '{game_name}' was exported to {game_folder}")
    print(f"[export] Run '{new_exe.name}' inside that folder to start the game.")
    return 0


# ---------------------------------------------------------------------------
# Entry point
# ---------------------------------------------------------------------------

def main() -> int:
    print("Aurora game exporter")
    print("-" * 40)

    raw_output = input("Output folder path (parent): ").strip().strip('"')
    if not raw_output:
        print("[error] No output folder provided.")
        return 1

    game_name = input("Game name (used for the .exe and folder): ").strip()
    if not game_name:
        print("[error] No game name provided.")
        return 1

    # Clean the name early so both the .exe and the folder name are valid.
    clean_name = game_name.strip()
    if clean_name.lower().endswith(".exe"):
        clean_name = clean_name[:-4]
    if not clean_name:
        print("[error] The game name cannot be empty.")
        return 1

    # The user picks the PARENT folder; the export goes into a NEW folder
    # named after the game, created inside it (e.g. Desktop/block breakers/).
    chosen = Path(raw_output).expanduser().resolve()
    game_folder = chosen / clean_name

    return export_game(game_folder, game_name)


if __name__ == "__main__":
    sys.exit(main())