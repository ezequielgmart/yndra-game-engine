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
│ (GAME) RUNTIME HOST (aurora/runtime + aurora/sdk/runtime)                   │
│   WinRuntime.cpp: main() -> BootstrapRun(opts)                       │
│   BootstrapRun: backends + config + loop + teardown                  │
│   Runtime (main loop)                                                │
└───────────────────────────────┬──────────────────────────────────────┘
                                │ uses
┌───────────────────────────────▼──────────────────────────────────────┐
│ RUNTIME / ORCHESTRATION                                              │
│   Runtime (main loop)                                                │
│   World (singleton: scenes, config, input/audio, debug) + EventBus   │
│   SceneManager (JSON -> Scene), Scene, GameObject, Component         │
│   Clock + Time                                                       │
└───────────────────────────────┬──────────────────────────────────────┘
                                │ calls
┌───────────────────────────────▼──────────────────────────────────────┐
│ SYSTEMS (know components, never entity names)                        │
│   RenderSystem  ·  BasicPhysicsSystem  ·  AudioManager               │
│   abstract contracts: IRenderer  ·  IInput  ·  IAudio                │
└───────────────────────────────┬──────────────────────────────────────┘
                                │ implemented by
┌───────────────────────────────▼──────────────────────────────────────┐
│ BACKENDS (the only place SDL is included)                            │
│   SDLRenderer (IRenderer)  ·  SDLInput (IInput)  ·  SDLAudio (IAudio)│
│   ResourcesManager (asset index; textures/audio/fonts/bytes, caches) │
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




| `components` | `components/` | `Component` base with lifecycle hooks; `Transform` / `RectTransform`, `Body2D`, `SpriteRender`, `TextRender`, `AudioSource2D` (per-entity sound emitter, holds a logical clip key + volume), `BoxCollider` / `CircleCollider` / `Collider` (+ `Layer`), `UIFlat`, `CustomBehaviour`, and `ComponentRegistry`. |
| `scene` | `scene/` | `Scene` owns game objects, assigns monotonic ids, attaches a mandatory `Transform`, fans out `update` / `fixedUpdate`, performs the deferred destroy sweep. `SceneManager` translates level JSON into a `Scene`, instantiates prefabs and applies `AudioSource2D` `clip`/`volume` data. |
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
| `IRenderer` / `IInput` / `IAudio` | `BootstrapRun` | Instantiated inside `BootstrapRun`, passed as non-owning pointers to `Runtime` and `World`, and shut down after the loop returns. |
| `AudioManager` | `World` (`std::unique_ptr`) | Built by `World::setAudio(IAudio*)` around the borrowed backend; passing `nullptr` detaches audio and gameplay audio calls become safe no-ops. |
| Level / prefab / audio bytes | caller | `ResourcesManager` returns raw bytes; parsing is `SceneManager`'s job (audio decoding is `SDLAudio`'s). |

Destruction is **deferred**: components call `GameObject::requestDestroy()`, and
`Scene::flushDestroyRequests()` performs the actual removal at a safe point in
the loop (never during a callback). `dontDestroyOnLoad()` marks an object
`perpetual_` so `requestDestroy()` is ignored and it survives `clearAllObjects`.

---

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

## 4. How the parts are assembled (startup sequence)
`BootstrapRun` (`aurora/sdk/runtime/bootstrap.cpp`) is the only composition
root. It runs, in order:

1. **Resolve the config root** (`opts.configRoot` → `<exeDir>/config` →
   `./config` → dev-only `AURORA_DEV_CONFIG_DIR` macro) and inject it into
   `World`.
2. **Create the concrete backends** (`SDLRenderer`, `SDLAudio`, `SDLInput`)
   for the full lifetime of the run.
3. **Load `project.json`** and resolve the effective window size/title
   (`opts` > `project.json` > engine default).
4. **Init the renderer** (fatal on failure), init audio (non-fatal), inject
   input into `World` before the loop starts.
5. **Create and run `Runtime`** (forwarding `clearColor`); `run()` blocks until
   quit.
6. **Teardown**: `audio.shutdown()`, then `renderer.shutdown()`. `Runtime`'s
   destructor frees GPU resources while the renderer is still alive.

The host (`aurora/runtime/WinRuntime.cpp`) is a thin `main()` that only fills a
`BootstrapOptions` and calls `BootstrapRun`. Games add no C++ entrypoint.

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

A game lives under `examples/<game>/` and is **pure data**: the engine executable
is built from `aurora/sdk` + `aurora/runtime` only (no game `main.cpp` or game
`src/**/*.cpp` is compiled in). The game folder is discovered at runtime through
`project.json`:

```
examples/<game>/
  export.py                   # interactive exporter (copies runtime template + data)
  config/project.json         # name, display, boot scene, paths, game_events
  levels/*.json               # level definitions (game_objects + components)
  assets/
    assets_index.json         # auto-generated master index (source of truth in dev)
    *.png, fonts/*.ttf        # referenced by logical key
    audio/*.ogg, *.wav        # sound effects, referenced by logical key
    prefabs/*.json            # prefab templates + auto-generated prefabs_index.json
    scripts/**/*.py           # Python custom behaviours + auto-generated scripts_index.json

> Release layout: `dist/` contains `aurora.exe`, the packed DLLs (via
> `pack_release.py`), the bundled Python stdlib under `python/`, and the game's
> `config/`, `levels/`, `assets/` folders copied next to the exe.
```

`assets/assets_index.json` is the master index produced by
`ResourcesManager::scanAssets()`: one recursive walk of `assets/` classifies
every file as texture / audio / font / script / prefab and records its short
name, domain-relative module and path. Every `dev*PathFor` resolver (textures,
fonts, audio, prefabs) and the script loader read from this index, so adding a
file is enough to make it resolvable — no path convention is hard-coded. When
the same short name exists twice, the first one found wins except audio, where
`.wav` takes precedence over `.ogg`.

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


