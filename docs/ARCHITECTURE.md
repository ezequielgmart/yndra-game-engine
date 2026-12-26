# Aurora Architecture

> **Aurora** is the C++ core of the **Yndra** project. Aurora provides the
> game-object + component runtime, systems and scripting layer. Yndra is the
> product built on top of it (the native editor, project packaging and export).
>
> At this point in the repository only **Aurora** exists (`aurora/sdk`) plus one
> sample game (`examples/brick_breakers`). The Yndra editor is planned, not
> implemented yet — see [Future Yndra features](#future-yndra-features).

---

## Table of Contents

1. [Layers at a glance](#1-layers-at-a-glance)
2. [Module responsibilities](#2-module-responsibilities)
3. [Ownership and lifetimes](#3-ownership-and-lifetimes)
4. [How the parts are assembled (startup sequence)](#4-how-the-parts-are-assembled-startup-sequence)
5. [The frame loop](#5-the-frame-loop)
6. [Dependency rules](#6-dependency-rules)
7. [Data files and conventions](#7-data-files-and-conventions)
8. [Future Yndra features](#8-future-yndra-features)

---

## 1. Layers at a glance

The core is layered bottom-up. Each layer only depends on the layer below it
(or on abstract interfaces), so backends and game code stay replaceable.

```
┌──────────────────────────────────────────────────────────────────────┐
│ GAME (examples/brick_breakers)                                       │
│   main.cpp: builds backends, configures World, starts Runtime        │
│   game components (C++) + game scripts (Python)                      │
└───────────────────────────────┬──────────────────────────────────────┘
                                │ uses
┌───────────────────────────────▼──────────────────────────────────────┐
│ RUNTIME / ORCHESTRATION                                              │
│   Runtime (main loop)                                                │
│   World (singleton: scenes, config, input, debug) + EventBus         │
│   SceneManager (JSON -> Scene), Scene, GameObject, Component         │
│   Clock + Time                                                       │
└───────────────────────────────┬──────────────────────────────────────┘
                                │ calls
┌───────────────────────────────▼──────────────────────────────────────┐
│ SYSTEMS (know components, never entity names)                        │
│   RenderSystem  ·  BasicPhysicsSystem                                │
│   abstract contracts: IRenderer  ·  IInput                           │
└───────────────────────────────┬──────────────────────────────────────┘
                                │ implemented by
┌───────────────────────────────▼──────────────────────────────────────┐
│ BACKENDS (the only place SDL is included)                            │
│   SDLRenderer (IRenderer)  ·  SDLInput (IInput)                      │
│   ResourcesManager (textures/fonts/level bytes, caches them)         │
└──────────────────────────────────────────────────────────────────────┘

CROSS-CUTTING
  scripting/  PythonEngine + PythonBindings (pybind11) + ScriptBehaviour
  math/       Vec2, Affine2D
  utils/      json_handler
```

---

## 2. Module responsibilities

| Module | Path (`aurora/sdk/…`) | Responsibility |
|---|---|---|
| `clock` | `clock/` | `Clock` measures real time between frames (`tick()`). `Time` exposes per-frame `delta()` and pause state. |
| `math` | `math/` | `Vec2` and `Affine2D` value types used by transforms and physics. |
| `game_objects` | `game_objects/` | `GameObject`: a plain container that owns components. No game logic. Holds id, name, parent/children links, destroy flags, input pointer. |
| `components` | `components/` | `Component` base with lifecycle hooks; `Transform` / `RectTransform`, `Body2D`, `SpriteRender`, `TextRender`, `BoxCollider` / `CircleCollider` / `Collider` (+ `Layer`), `UIFlat`, `CustomBehaviour`, and `ComponentRegistry`. |
| `scene` | `scene/` | `Scene` owns game objects, assigns monotonic ids, attaches a mandatory `Transform`, fans out `update` / `fixedUpdate`, performs the deferred destroy sweep. `SceneManager` translates level JSON into a `Scene` and instantiates prefabs. |
| `runtime` | `runtime/` | `Runtime` owns the main loop and the `ResourcesManager`. Pumps events, runs the fixed physics phase, the per-frame update, and rendering. |
| `world` | `world/` | `World` singleton: owns all `Scene`s, project config (name, display, boot scene, asset/level roots), input pointer, debug flags, layer collision matrix. `EventBus` (synchronous, name-keyed, JSON payloads) and `EventRegistry` (validates event names/payloads from `project.json`). |
| `systems/render` | `systems/render/` | `IRenderer` contract; `RenderSystem` iterates a scene and draws `Transform`+`SpriteRender` (plus `TextRender`) and, in debug mode, collider outlines. `SDLRenderer` is the concrete backend. |
| `systems/input` | `systems/input/` | `IInput` contract (`isKeyDown`, event intake). `SDLInput` is the concrete backend; `Key` enumerates keys. |
| `systems/physics` | `systems/physics/` | `BasicPhysicsSystem`: collects colliders across all scenes, tests pairs, fires `onCollisionEnter`/trigger hooks, resolves dynamic bodies. |
| `data` | `data/` | `ResourcesManager`: loads `project.json`, level/prefab bytes, textures and fonts through `IRenderer`, caches handles, scans `assets/scripts` and `assets/prefabs` and regenerates their `*_index.json`. |
| `scripting` | `scripting/` | `PythonEngine` (initializes the embedded interpreter, adds script folders to `sys.path`), `PythonBindings` (exposes engine types to the `aurora` Python module via pybind11), `ScriptBehaviour` (C++ component bridging the 9 lifecycle hooks to a Python instance). |
| `utils` | `utils/` | `json_handler` for JSON file access. |

---

## 3. Ownership and lifetimes

These rules are contractual; violating them causes dangling pointers.

| Object | Owner | Notes |
|---|---|---|
| `Scene` | `World` (`std::vector<std::unique_ptr<Scene>>`) | Never owned by the caller. Created through `World::createScene`. |
| `GameObject` | `Scene` (`std::vector<std::unique_ptr<GameObject>>`) | `createGameObject` returns a **non-owning** raw pointer. Ids are monotonic and never reused. |
| `Component` | `GameObject` | `addComponent<T>()` returns a non-owning pointer. One component per type (`Transform`/`RectTransform` counts as the same slot). |
| `ResourcesManager` | `Runtime` (`std::unique_ptr`) | Declared after `renderer_` so it is destroyed **first**, freeing GPU textures while the renderer is still alive. |
| `IRenderer` / `IInput` | the game (`main.cpp`) | Passed as non-owning pointers; `Runtime` and `World` only borrow them. |
| Level / prefab bytes | caller | `ResourcesManager` returns raw bytes; parsing is `SceneManager`'s job. |

Destruction is **deferred**: components call `GameObject::requestDestroy()`, and
`Scene::flushDestroyRequests()` performs the actual removal at a safe point in
the loop (never during a callback). `dontDestroyOnLoad()` marks an object
`perpetual_` so `requestDestroy()` is ignored and it survives `clearAllObjects`.

---

## 4. How the parts are assembled (startup sequence)

`examples/brick_breakers/main.cpp` shows the only supported assembly order:

1. **Construct the concrete backends** — `SDLRenderer renderer;` (and later `SDLInput input;`).
2. **Point `World` at the config and project roots** — `World::setProjectConfigRoot(...)`, then a temporary `ResourcesManager` parses `project.json` into `ProjectConfigData` and `World::applyProjectConfig(cfg)` sets name, display, boot scene key and asset/level roots.
3. **Init the renderer** — `renderer.init(title, width, height)` using the display values from `World`.
4. **Construct `Runtime`** — `Runtime runtime{&renderer};`. The constructor builds the `ResourcesManager` (needs the renderer) and registers it on `World`.
5. **Inject input** — `World::setInput(&input)` before any object is created; `Runtime` also re-injects it into every scene each frame.
6. **Run** — `runtime.run()` blocks until quit.

Inside `Runtime::run()` the assembly continues in this fixed order:

- Load `project.json` (again, via the owned `ResourcesManager`) and apply it.
- Load the **event registry** (`EventRegistry` validates `game_events`).
- **Start Python before any scene is built**: scripts are scanned from
  `<assetsRoot>/scripts`, every discovered folder is added to `sys.path`, then
  `PythonEngine::init` starts the interpreter. If it fails, the game still runs
  and script components stay inert.
- Create the **boot scene** from `getGameSceneBootKey()`, request the level load
  with `SceneManager::loadScene(key)` and apply it once with
  `processPendingSceneLoad()`.
- Create one `RenderSystem` and **one shared `BasicPhysicsSystem`** for the whole
  game (all scenes collide against the same pool).
- Enter the loop.

---

## 5. The frame loop

`Runtime::run()` executes, in strict order, on every iteration:

1. **Pump events** — `renderer_->pumpEvents(*input)`; returns `false` on quit.
2. **Debug toggle** — edge-triggered `Escape` flips `World::setDebugModeOn`.
3. **Clamp frame delta** — `Clock::tick()`, capped at `kMaxDt = 0.25s` so a stall cannot teleport bodies.
4. **Fixed phase** — `accumulator += frameDelta`; while `accumulator >= kFixedDt` (`1/120s`):
   - `Scene::fixedUpdate(kFixedDt)` on every scene (integration: `Body2D`);
   - `BasicPhysicsSystem::step(scenePtrs)` once, over **all** scenes at once (detect + resolve + trigger enter/exit).
5. **Destroy sweep** — `Scene::flushDestroyRequests()` on every scene (safe point).
6. **Pending scene load** — `SceneManager::processPendingSceneLoad()` (safe point).
7. **Per-frame phase** — `time_.beginFrame(frameDelta, false)` then `Scene::update(time_.delta())` on every scene.
8. **Render** — `beginFrame()`, `clear(...)`, `RenderSystem::draw(...)` per scene, plus `drawColliders(...)` when debug mode is on, then `endFrame()`.

The fixed step size is the determinism guarantee: physics always advances in
constant `kFixedDt` increments regardless of framerate. Gameplay that follows
real time (input, UI, AI) belongs in `onUpdate`; integration belongs in
`onFixedUpdate`.

Event handlers run **synchronously inside `publish()`** and must not destroy
game objects or mutate collections being iterated; they should set a flag that
the owning system consumes after the loop.

---

## 6. Dependency rules

- **SDL is isolated.** Only `SDLRenderer.cpp` and `SDLInput.cpp` include SDL
  headers. `IRenderer.h` and `IInput.h` forward-declare `SDL_Event` at most; the
  engine depends on the contracts, never on the backend.
- **Systems know components, not entities.** `RenderSystem` and
  `BasicPhysicsSystem` never reference `Player`, `Ball` or `Brick`; any object
  with the right components participates.
- **`IRenderer.h` must not include `resource_manager.h`.** The dependency goes
  the other way (`ResourcesManager` needs `IRenderer&`), and keeping the
  direction avoids a header cycle.
- **One shared singleton each:** `World`, `EventBus`, `ComponentRegistry`,
  `PythonEngine`. All are non-copyable and accessed via `instance()`.
- **Self-registration:** a component is added to the registry with
  `AURORA_REGISTER_COMPONENT("Name", Type)` at the bottom of its `.cpp`; the
  unique flag travels with the registration (`python` behaviours are
  repeatable, built-in components are unique).
- **Python is optional at runtime:** failure to initialize the interpreter is
  reported but not fatal.

---

## 7. Data files and conventions

A game lives under `examples/<game>/` (the build globs its `src/**/*.cpp` and
compiles `main.cpp`):

```
examples/<game>/
  main.cpp                    # assembly entry point
  config/project.json         # name, display, boot scene, paths, game_events
  levels/*.json               # level definitions (game_objects + components)
  assets/
    *.png, fonts/*.ttf        # referenced by logical key
    prefabs/*.json            # prefab templates + auto-generated prefabs_index.json
    scripts/**/*.py           # Python custom behaviours + auto-generated scripts_index.json
```

Level JSON is a list of `game_objects`; each has an `entity_id`, an optional
`parent` and `prefab`, and a `components` array of `{ "type": …, "data": … }`.
Component `type` is either a built-in name (`Transform`, `BoxCollider`,
`SpriteRender`, `TextRenderer`, `UIFlat`, `RectTransform`, …) or the **short
name** of a Python script (`PaddleController`, `BallMotor`), resolved by
`ResourcesManager::findScriptModule` to a folder-qualified module that the
registry registers under the short name.

Python scripts subclass the exposed `CustomBehaviour`; the module name maps to
the class name (`ball_motor.py` → `class BallMotor`), and the C++ side injects
`game_object` once and caches each hook callable, so a missing hook is a single
boolean check per frame. Exceptions in Python are logged and skip the hook —
they never crash the engine.

---

## 8. Future Yndra features

These belong to **Yndra**, the product built on top of the Aurora core. None of
them are implemented in this repository yet; they are listed here so the
architecture can grow into them without redesign.

1. **Full native editor (Windows first) in C++** — scene hierarchy, inspector,
   viewport, and the ability to open the project in VS Code to edit code there.
2. **Project export (cook) with `.pack` files** — a bundled archive that protects
   assets and game code.
3. **Android export** — packaging games so they can be run on Android devices.
4. **Third-party framework support** — the ability to accept external frameworks
   into a project.

The core already leaves the seams for this: `IRenderer` / `IInput` keep the
backends replaceable, `ResourcesManager` is the single place that knows the
on-disk layout (so a `.pack` reader can be dropped in behind the same API), the
level/prefab JSON is the editor↔runtime contract, and `ComponentRegistry`
allows new component factories to be registered from outside the core.
```

---

## Paso 2 — `docs/engine/README.md`

> Este reemplaza el `README.md` de la raíz (cópialo también ahí si ese es el destino final). El formato de instalación usa los nombres reales de `CMakeLists.txt` y `main.py`.

```markdown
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

---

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
python main.py --build        # configure (if needed) + incremental build
python main.py --build --run  # build, then launch the executable
python main.py --run          # launch the already-built executable
```

The first `--build` configures CMake into `build/` with the Ninja generator;
later builds are incremental. `CONFIGURE_DEPENDS` in `CMakeLists.txt` picks up
newly added `.cpp` files automatically, so no manual reconfigure is needed. The
result is `build/aurora.exe`.

You can also drive CMake directly:

```bash
cmake -S . -B build -G Ninja
cmake --build build
./build/aurora.exe
```

The sample game expects to be launched with `build/` as the working directory
(it resolves `../examples/brick_breakers/...`). `python main.py --run` already
sets that working directory for you.

**Controls in the sample game:** move the paddle with the keyboard; press
`Escape` to toggle the collider debug overlay.

---

## How a Project Is Laid Out

A game is a folder under `examples/`:

```
examples/brick_breakers/
  main.cpp                    # assembles backends, World config, Runtime
  config/project.json         # project name, display size, boot scene, paths, game events
  levels/*.json               # level definitions (game_objects + components)
  assets/
    *.png                     # sprites, referenced by logical key
    fonts/*.ttf               # fonts, referenced by logical key (e.g. fonts/press_start)
    prefabs/*.json            # prefab templates (+ prefabs_index.json, auto-generated)
    scripts/**/*.py           # Python behaviours (+ scripts_index.json, auto-generated)
```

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
  runtime/                 # Runtime (main loop)
  world/                   # World singleton, EventBus, EventRegistry
  systems/render/          # IRenderer, RenderSystem, SDLRenderer
  systems/input/           # IInput, SDLInput, Key
  systems/physics/         # BasicPhysicsSystem
  data/                    # ResourcesManager
  scripting/               # PythonEngine, PythonBindings, ScriptBehaviour
  utils/                   # json_handler

examples/brick_breakers/   # sample game built on Aurora
docs/engine/               # engine documentation (this directory)
main.py                    # CMake wrapper (--build / --run)
CMakeLists.txt             # core + sample game target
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