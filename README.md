# Yndra — Aurora Core

**Yndra** is a game engine project. **Aurora** is its C++ core: a
game-object + component runtime with SDL rendering and input, 2D physics, and
embedded Python scripting for gameplay logic.

The repository at this point contains:

- **Aurora** (`aurora/sdk`) — the engine core: game objects, components, scenes,
  world/event bus, render/input/physics systems, resource manager and the
  Python scripting bridge.
- **A sample game** (`examples/brick_breakers`) — a Brick Breaker built on Aurora
  and defined with JSON levels and Python behaviours.

The **Yndra editor** (native C++ app, project cooking, Android export) is
planned and not part of this repository yet — see [Future features](#future-features).

> Naming: **Aurora** is the core library; **Yndra** is the product/editor built on
> top of it. The CMake project is named `YndraGameEngine` and its executable
> target is `aurora`.



## Table of Contents

- [What Aurora Is](#what-aurora-is)
- [Requirements](#requirements)
- [Install](#install)
- [Build and Run](#build-and-run)
- [How a Project Is Laid Out](#how-a-project-is-laid-out)
- [Writing Gameplay](#writing-gameplay)
- [Repository Structure](#repository-structure)
- [Documents](#documents)
- [Future features](#future-features)
- [License](#license)
- [Dependencies](#dependencies)

---

## What Aurora Is

Aurora is a **C++20** engine core designed so that:

- **Composition over inheritance** — a `GameObject` is a plain container of
  `Component`s (one per type); behaviour and appearance come entirely from the
  components attached to it.
- **The C++ core does the heavy lifting** — the main loop, rendering, input,
  physics and component dispatch all run in C++.
- **Gameplay is written in embedded Python** — `CustomBehaviour` subclasses in
  `.py` files are loaded by a `ScriptBehaviour` component; the 9 lifecycle hooks
  are forwarded from C++ to Python, and a Python exception never crashes the
  engine.
- **Backends are replaceable** — SDL is isolated behind the `IRenderer` and
  `IInput` interfaces.
- **Scenes and prefabs are data** — level and prefab definitions are JSON, which
  keeps the runtime and the future editor on the same contract.

For the internal design (ownership, startup sequence, frame loop, dependency
rules) read [`ARCHITECTURE.md`](./ARCHITECTURE.md).

---

## Requirements

Windows with the MSYS2 toolchain is the supported development setup. Aurora
builds with CMake and Ninja and links against:

- **Compiler:** MinGW-w64 `g++` (C++20)
- **CMake** ≥ 3.20 and **Ninja**
- **SDL2**, **SDL2_image**, **SDL2_ttf**
- **nlohmann_json**
- **Python 3** from the `mingw64` environment (the `py -3` / python.org install
  uses MSVC libraries that MinGW cannot link against)
- **pybind11** — fetched automatically by CMake via `FetchContent` (cached in
  `build/` after the first configure)

Note that `CMakeLists.txt` expects the libraries under `C:/msys64/mingw64` (and
copies `SDL2.dll`, `SDL2_image.dll` and `libpython3.14.dll` next to the
executable after building). Adjust those paths if your MSYS2 installation is
elsewhere.

---

## Install

1. Install MSYS2 and open the **MINGW64** (or UCRT64) shell.
2. Install the toolchain and libraries:

   ```bash
   pacman -S --needed \
     mingw-w64-x86_64-gcc \
     mingw-w64-x86_64-cmake \
     mingw-w64-x86_64-ninja \
     mingw-w64-x86_64-SDL2 \
     mingw-w64-x86_64-SDL2_image \
     mingw-w64-x86_64-SDL2_ttf \
     mingw-w64-x86_64-nlohmann_json
   ```

   Python must be the **MSYS2 mingw64** build; check with `python -c "import sys; print(sys.executable)"`.

3. Clone the repository and use the build wrapper from the project root (it
   uses the MSYS2 python as well, so run it from the MSYS2 shell).

---

## Build and Run

The root `main.py` is a thin CMake wrapper. It requires an explicit flag — with
no flags it prints usage:

```bash
python main.py --build             # build Release + stage data + pack dist/
python main.py --build --run       # build Release, then launch dist/aurora.exe
python main.py --run               # launch the already-built executable
python main.py --build --debug     # build Debug into build/
python main.py --build --release   # build Release explicitly
```

Release builds go to `dist/`, use the GUI subsystem (no console window) and are
packed by `pack_release.py`: the executable's DLL dependencies are resolved with
`ldd` (full transitive tree) and the Python stdlib is bundled under
`dist/python/`, so `dist/` runs on a clean Windows machine without MSYS2 or
Python. After packing, `main.py` verifies the portable layout and aborts if any
mandatory file is missing. Debug builds go to `build/` and stay console apps.

`CONFIGURE_DEPENDS` in `CMakeLists.txt` picks up newly added `.cpp` files
automatically, so no manual reconfigure is needed. You can also drive CMake
directly:

```bash
cmake -S . -B build -G Ninja
cmake --build build
./build/aurora.exe
```

**Controls in the sample game:** move the paddle with the keyboard; press
`Escape` to toggle the collider debug overlay.

---

## Export a Game


A game is data, not code: the `aurora` executable is built from the engine SDK
plus the thin Windows host, and a game is a folder with `config/`, `levels/`
and `assets/`. Each sample game ships an interactive exporter:

```bash
python examples/brick_breakers/export.py
```

It then:

1. Asks for an output **parent** folder and a **game name**.
2. Creates `<parent>/<game name>/` (replacing it if it already exists; the
   parent folder itself is never deleted).
3. Locates the runtime template at `templates/runtime/Win32` (by walking up the
   repo tree) and copies it into the game folder, skipping `_deps`,
   `__pycache__` and `*.pyc`.
4. Renames `aurora.exe` to `<game name>.exe`.
5. Copies the game's `assets/`, `config/` and `levels/` folders next to the
   renamed executable.

The exported folder is self-contained: double-click `<game name>.exe` inside it
to play. (`templates/` is a generated artifact and is git-ignored.)

## How a Project Is Laid Out

A game lives under `examples/<game>/` and is **pure data**: the engine executable
is built from `aurora/sdk` + `aurora/runtime` only (no game `main.cpp` or game
`src/**/*.cpp` is compiled in). The game folder is discovered at runtime through
`project.json`:

```
examples/brick_breakers/
  export.py                   # interactive exporter (template + game data)
  config/project.json         # project name, display size, boot scene, paths, game events
  levels/*.json               # level definitions (game_objects + components)
  assets/
    *.png                     # sprites, referenced by logical key
    fonts/*.ttf               # fonts, referenced by logical key (e.g. fonts/press_start)
    prefabs/*.json            # prefab templates (+ prefabs_index.json, auto-generated)
    scripts/**/*.py           # Python behaviours (+ scripts_index.json, auto-generated)
```

---
Note that `CMakeLists.txt` expects the libraries under `C:/msys64/mingw64` (and
copies `SDL2.dll`, `SDL2_image.dll`, `SDL2_mixer.dll`, `SDL2_ttf.dll` and
`libpython3.14.dll` next to the executable after building). Adjust those paths
if your MSYS2 installation is elsewhere. For Release, `pack_release.py` runs
`ldd` to collect the full transitive DLL tree (from `mingw64` and `ucrt64`) and
bundles the Python stdlib.
---

`config/project.json` defines the project:

```json
{
  "project_name": "Block Breakers",
  "width": 900,
  "height": 900,
  "game_scene_boot": "bootstrap",
  "paths": { "assets": "assets", "levels": "levels", "config": "config" },
  "game_events": {
    "ScoreChanged": { "payload": { "score": "int" } }
  }
}
```

A level is a list of `game_objects`; each entity has an `entity_id`, an optional
`parent` (hierarchy) and `prefab`, and a `components` array:

```json
{
  "entity_id": "paddle-1",
  "components": [
    { "type": "Transform", "data": { "x": 400.0, "y": 850.0 } },
    { "type": "BoxCollider", "data": { "width": 180.0, "height": 20.0 } },
    { "type": "SpriteRender", "data": { "sprite": "paddle_white_125x25", "width": 180.0, "height": 20.0 } },
    { "type": "PaddleController", "data": {} }
  ]
}
```

Component `type` is either a built-in component name or the **short name** of
a Python script. The script index (`assets/scripts/scripts_index.json`) is
regenerated by the engine on every run; sub-folders under `scripts/` are
discovered automatically, so a Python import inside a script can just name the
module (`import BrickSpawner`) regardless of the folder.

---

## Writing Gameplay

### Python (recommended for game logic)

Create `assets/scripts/<Folder>/MyBehaviour.py` with a class matching the file
name in PascalCase, inheriting the exposed `CustomBehaviour`:

```python
from aurora import CustomBehaviour

class BallMotor(CustomBehaviour):
    def on_update(self, dt: float) -> None:
        self.game_object.transform.x += 60.0 * dt
```

Attach it in a level with `{ "type": "BallMotor", "data": {} }`. Available hooks:
`on_init`, `on_enable`, `on_disable`, `on_destroy`, `on_update`,
`on_fixed_update`, `on_collision_enter`, `on_trigger_enter`, `on_trigger_exit`.
The full Python API is described in [`scripting/python-bindings-api.md`](./scripting/python-bindings-api.md).

### C++ (for engine components)

Derive from `Component`, override only the hooks you need, and self-register at
the bottom of the `.cpp`:

```cpp
#include "components/component_base.h"
#include "components/transform/transform.h"

namespace aurora {

class DriftRight : public Component {
public:
    using Component::Component;

    void onUpdate(float dt) override {
        if (auto* t = getOwner()->getComponent<Transform>()) {
            t->setX(t->getX() + 120.0f * dt);
        }
    }
};

} // namespace aurora

AURORA_REGISTER_COMPONENT("DriftRight", DriftRight)
```

The registry lets a level JSON create it by string name. Per-component details
are in [`components/`](./components/).

---

## Repository Structure

```
aurora/sdk/                # Aurora core (C++20, namespace aurora)
  clock/                   # Clock + Time
  math/                    # Vec2, Affine2D
  game_objects/            # GameObject
  components/              # Component base, Transform/RectTransform, Body2D,
                           #   SpriteRender, TextRender, Colliders, UIFlat,
                           #   CustomBehaviour, ComponentRegistry
  scene/                   # Scene + SceneManager
  runtime/                 # Runtime (main loop) + Bootstrap (entrypoint)
  world/                   # World singleton, EventBus, EventRegistry
  systems/render/          # IRenderer, RenderSystem, SDLRenderer
  systems/input/           # IInput, SDLInput, Key
  systems/physics/         # BasicPhysicsSystem
  data/                    # ResourcesManager
  scripting/               # PythonEngine, PythonBindings, ScriptBehaviour
  utils/                   # json_handler

aurora/runtime/            # Windows host: WinRuntime.cpp (main -> BootstrapRun)
examples/brick_breakers/   # sample game (data only) + export.py
examples/snake/            # second sample game + export.py
docs/                      # ARCHITECTURE.md + engine reference
main.py                    # CMake wrapper (--build / --run / --release / --debug)
pack_release.py            # Release DLL packer (ldd) + Python stdlib bundler
CMakeLists.txt             # engine target (SDK + runtime host only)
```

---

## Documents

- [`ARCHITECTURE.md`](./ARCHITECTURE.md) — system skeleton: layers, ownership,
  startup sequence, frame loop, dependency rules.
- [`components/`](./components/) — `Component`, `Transform`, `Body2D`,
  `SpriteRender`, colliders, `CustomBehaviour`, `ComponentRegistry`.
- [`systems/`](./systems/) — `IRenderer`/`SDLRenderer`/`RenderSystem`,
  `IInput`/`SDLInput`, `BasicPhysicsSystem`.
- [`features/`](./features/) — `Clock & Time`, `EventBus`, `GameObject`,
  `Runtime`, `Scene`, `World`.
- [`scripting/python-bindings-api.md`](./scripting/python-bindings-api.md) —
  Python API exposed by Aurora.
- [`docs/engine/features/Bootstrap.md`](./docs/engine/features/Bootstrap.md) —
engine entrypoint (`BootstrapRun`) and startup/teardown sequence.

---

## Future features

These are planned for **Yndra**, the project built on the Aurora core. They are
not implemented in this repository yet.

1. **Full native editor (Windows first) in C++** — scene hierarchy, inspector,
   viewport, and the ability to link VS Code so code can be edited from there.
2. **Project export (cook) with `.pack` files** — a bundled archive to protect
   assets and game code.
3. **Android export** — the ability to export games to run on Android devices.
4. **Third-party framework support** — the ability to accept external
   frameworks.

---

## License

The engine and editor code are intended to be licensed under the **Mozilla
Public License 2.0 (MPL-2.0)**.

> **Note:** the final license choice still needs to be confirmed in the
> repository; see the [`LICENSE.md`](../../LICENSE.md) file at the root for the
> current license text.

MPL-2.0 is chosen as a balance between openness and real-world usability:

- **Commercial use is encouraged.** Games built with the engine may keep their
  own code closed.
- **The core stays open.** Improvements to the engine's own source files must
  remain open under MPL-2.0.
- **File-level copyleft.** MPL-2.0 applies per source file, so the engine stays
  open without affecting the user's game code.

---

## Dependencies

Aurora is written in **C++20** with an **embedded Python** scripting layer and
uses **SDL** behind its `IRenderer` / `IInput` backends.

- **SDL2** — rendering and input backend, isolated behind `IRenderer` and
  `IInput` (`SDLRenderer`, `SDLInput`).
- **SDL2_image** — image loading for textures.
- **SDL2_ttf** — text rendering.
- **nlohmann_json** — JSON parsing for project, level and prefab files.
- **pybind11** — exposes engine types to Python; fetched by CMake.
- **Python 3 (MSYS2 mingw64)** — embedded interpreter.

Third-party libraries retain their own licenses:

- *(to be filled in: list each bundled dependency and its license, e.g. SDL2 —
  zlib license, Python embedded runtime — PSF license)*

The `IRenderer` / `IInput` interfaces are reserved so the backend could be
migrated in the future without affecting game code.