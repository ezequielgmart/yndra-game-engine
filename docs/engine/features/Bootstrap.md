# Bootstrap (Engine Entrypoint)

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [struct BootstrapOptions](#41-struct-bootstrapoptions)
   - [int BootstrapRun(const BootstrapOptions& opts)](#42-int-bootstraprunconst-bootstrapoptions-opts)
5. [Startup sequence (step by step)](#5-startup-sequence-step-by-step)
6. [Notes and edge cases](#6-notes-and-edge-cases)

---

## 1. What it is

`BootstrapRun` is the **single engine entrypoint**. It is the only place that
knows how to build the concrete backends (SDL), resolve the game's config
root, start the loop and tear everything down in a safe order.

It lives in `aurora/sdk/runtime/bootstrap.h` / `.cpp` and is declared as
`aurora::BootstrapRun(const BootstrapOptions&)`.

The Windows host (`aurora/runtime/WinRuntime.cpp`) is a thin `main()` that only
fills a `BootstrapOptions` and calls `BootstrapRun`. The engine executable is
therefore **game-agnostic**: a game is just a data folder (`assets/`,
`config/`, `levels/`) discovered at runtime through `project.json`.

## 2. Purpose

`BootstrapRun` fulfills the role of **composition root**:

- **Resolves the config root.** Finds the folder that contains `project.json`
  (override → `<exeDir>/config` → `./config` → dev macro) and injects it into
  `World`.
- **Owns the concrete backends.** Creates the `SDLRenderer`, `SDLAudio` and
  `SDLInput` instances for the full lifetime of the run; nothing above sees the
  SDL types.
- **Loads `project.json` before windowing.** The window size/title come from
  the project config unless the caller overrides them in `BootstrapOptions`.
- **Runs and tears down the loop.** Constructs a `Runtime` (forwarding the clear
  color) and runs it, then shuts audio and renderer down in the safe order.

It never references any game-specific name; the earlier hard-coded
`../examples/brick_breakers/config` fallback is gone.

## 3. How to use it

The host program is minimal:

```cpp
#include "runtime/bootstrap.h"

int main(int argc, char* argv[]) {
    (void)argc; (void)argv;
    aurora::BootstrapOptions opts;      // all defaults: read project.json
    return aurora::BootstrapRun(opts);
}
```

To override windowing or the clear color:

```cpp
aurora::BootstrapOptions opts;
opts.title      = "My Game";
opts.width      = 1280;
opts.height     = 720;
opts.clearColor = aurora::Color{20, 20, 30, 255};
return aurora::BootstrapRun(opts);
```

## 4. API Reference

### 4.1 `struct BootstrapOptions`

All fields have defaults; an empty struct is a valid call.

| Field | Type | Meaning |
|---|---|---|
| `configRoot` | `std::string` | Root containing `project.json`. Empty → resolution order in §5. |
| `title` | `std::string` | Window title. Empty → `project.json`'s `project_name`. |
| `width` | `int` | Window width. `0` → `project.json` / engine default (`800`). |
| `height` | `int` | Window height. `0` → `project.json` / engine default (`600`). |
| `clearColor` | `Color` | Frame clear color. Default `{0, 0, 0, 255}` (opaque black). |
| `bootSceneKey` | `std::string` | Boot scene override. Empty → `project.json`'s `game_scene_boot`. **Currently a no-op placeholder** (see §6). |

> Backend injection (`rendererOverride` / `audioOverride` / `inputOverride`) is
> intentionally **not modeled yet**: SDL2 is the only backend and the overrides
> would be speculative. Add them when a second backend or a headless mode
> exists.

### 4.2 `int BootstrapRun(const BootstrapOptions& opts)`

Runs the full engine lifecycle and **blocks until the user quits**. Returns `0`
on success, non-zero on failure (e.g. the renderer cannot start).

## 5. Startup sequence (step by step)

1. **Resolve and inject the config root** into `World`. Resolution order
   (first existing `project.json` wins):
   0. `opts.configRoot` (caller override);
   1. `<exeDir>/config` (self-contained `dist/` layout);
   2. `./config` (run from the project folder);
   3. `AURORA_DEV_CONFIG_DIR` — a compile-time macro injected by CMake in
      dev/Debug builds only; it does not exist in Release.
2. **Create the concrete backends** (`SDLRenderer`, `SDLAudio`, `SDLInput`).
3. **Load `project.json`** (via a throwaway `ResourcesManager`), apply it to
   `World`, then resolve the effective window size (`opts` > `project.json` >
   `800x600`) and title (`opts.title` > `project_name`).
4. **Initialize the renderer** (`init(title, width, height)`); if it fails,
   return immediately — without a window nothing else can run. Then inject and
   initialize audio (a failed audio init is non-fatal) and inject input into
   `World` *before* the `Runtime` so components created on first scene load
   already see a valid input pointer.
5. **Run the loop**: `Runtime runtime{&renderer, opts.clearColor}; runtime.run();`.
6. **Teardown**: `audio.shutdown()`, then `renderer.shutdown()`. `Runtime`'s
   destructor already shut Python down and freed GPU resources while the
   renderer was still alive.

## 6. Notes and edge cases

- **Single composition root.** Only `bootstrap.cpp` instantiates concrete SDL
  types; the rest of the engine depends on `IRenderer` / `IInput` / `IAudio`.
- **Dev config macro is dev-only.** `AURORA_DEV_CONFIG_DIR` is defined by CMake
  in dev/Debug builds and absent in Release, so a distributed executable only
  looks next to itself. A missing `project.json` in Release fails cleanly.
- **`bootSceneKey` is a placeholder.** `World` has no setter for the boot scene
  yet, so the field is accepted and documented but currently ignored.
- **Audio failure is non-fatal** (logged to stderr, the game runs silently).
- **Teardown order matters.** `Runtime` must be destroyed before
  `renderer.shutdown()`, because its destructor frees GPU textures through the
  renderer. `BootstrapRun` keeps `renderer`/`audio`/`input` alive for the whole
  `run()`.
```

---
