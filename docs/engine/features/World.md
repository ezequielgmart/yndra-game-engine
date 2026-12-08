# World (Global Runtime Services Singleton)

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [static World& instance()](#41-static-world-instance)
   - [void loadScene(Scene& scene)](#42-void-loadscenescene-scene)
   - [Scene* getLoadedScene() const](#43-scene-getloadedscene-const)
   - [void setDebugModeOn(bool value)](#44-void-setdebugmodeonbool-value)
   - [bool getDebugModeOn() const](#45-bool-getdebugmodeon-const)
   - [GameObject* createGameObject(const std::string& name, float x = 0.0f, float y = 0.0f)](#46-gameobject-creategameobjectconst-stdstring-name-float-x--00f-float-y--00f)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`World` is a **process-wide singleton that exposes global runtime services**.
It gives any part of the engine or game code a single access point to the
currently active `Scene`, the global debug-mode flag, and a convenience wrapper
for spawning game objects without threading a `Scene&` reference everywhere.

It lives in `aurora/sdk/world/world.h` / `.cpp` and is declared as
`class aurora::World`.

## 2. Purpose

`World` fulfills the role of **global service locator** for a small set of
runtime-wide concerns:

- **Holds a non-owning pointer to the active `Scene`.** Loaded once via
  `loadScene`, retrieved via `getLoadedScene`. The `World` *borrows* the scene;
  it does not own it (the engine/`Runtime` owns the actual `Scene`).
- **Exposes the global debug flag.** A single boolean (`debug_mode_on`, default
  `true`) that systems query to enable/disable debug overlays (e.g. collider
  drawing in `Runtime`).
- **Convenience object creation.** `createGameObject` forwards to the loaded
  scene, so code can spawn objects without carrying a `Scene&` — with a safe
  `nullptr` return when no scene is loaded.
- **Provides singleton access.** `World::instance()` yields the single shared
  `World`, usable from anywhere.

It is deliberately a global singleton for now (mirroring `EventBus::instance()`);
if isolation/testing later needs multiple worlds, this could be refactored to
explicit injection.

## 3. How to use it

The engine points `World` at the active scene at startup, then any system or
component reaches global services through `World::instance()`.

### Example: wiring and using the world

```cpp
#include "world/world.h"
#include "scene/scene.h"

aurora::Scene scene;
// ... build the scene ...

// 1) Register the active scene with the singleton.
aurora::World::instance().loadScene(scene);

// 2) Spawn objects anywhere via the singleton (no Scene& needed).
aurora::GameObject* ball = aurora::World::instance().createGameObject("ball", 100.0f, 120.0f);

// 3) Query/toggle global debug mode.
bool debug = aurora::World::instance().getDebugModeOn();
aurora::World::instance().setDebugModeOn(!debug);

// 4) Retrieve the loaded scene when you need it.
if (aurora::Scene* active = aurora::World::instance().getLoadedScene()) {
    // use active
}
```

## 4. API Reference

### 4.1 `static World& instance()`

Returns the single, shared `World` instance. Implemented as a **Meyers singleton**
(a function-local `static`), so it is lazily created on first use and
destroyed at program exit. Thread-safe initialization is guaranteed since C++11.

**Example:**

```cpp
aurora::World& world = aurora::World::instance(); // always the same object
```

### 4.2 `void loadScene(Scene& scene)`

Stores a **non-owning pointer** to the given scene as the active scene
(`_scene = &scene`). The `World` does not own or copy the scene — the caller
(the engine / `Runtime`) must keep the `Scene` alive for as long as it is
registered.

**Example:**

```cpp
aurora::World::instance().loadScene(scene); // scene must outlive this registration
```

### 4.3 `Scene* getLoadedScene() const`

Returns the currently registered scene, or `nullptr` if `loadScene` has not been
called yet. The returned pointer is **non-owning**.

**Example:**

```cpp
if (aurora::Scene* scene = aurora::World::instance().getLoadedScene()) {
    scene->update(dt);
}
```

### 4.4 `void setDebugModeOn(bool value)`

Sets the global debug-mode flag. Systems read this to decide whether to draw
debug visuals (e.g. `Runtime` uses it to gate `drawColliders`).

**Example:**

```cpp
aurora::World::instance().setDebugModeOn(true); // show collider overlays
```

### 4.5 `bool getDebugModeOn() const`

Returns the current global debug-mode flag. Defaults to `true` at construction.

**Example:**

```cpp
if (aurora::World::instance().getDebugModeOn()) {
    // draw debug information this frame
}
```

### 4.6 `GameObject* createGameObject(const std::string& name, float x = 0.0f, float y = 0.0f)`

Convenience wrapper that creates a `GameObject` in the loaded scene. If **no
scene is loaded** (`_scene == nullptr`), it returns `nullptr` without
dereferencing; otherwise it forwards to `Scene::createGameObject(name, x, y)` and
returns the same **non-owning** pointer the scene gives back. The scene still
owns the object.

`x` / `y` default to `0.0f`, matching `Scene::createGameObject`.

**Example:**

```cpp
auto* ball = aurora::World::instance().createGameObject("ball", 100.0f, 120.0f);
if (!ball) {
    // no scene loaded (or creation failed); nothing spawned
}
```

## 5. Notes and edge cases

- **Singleton access is global.** `World::instance()` is reachable from anywhere,
  which makes it convenient but creates hidden coupling. Prefer passing
  `Scene&` / dependencies explicitly where practical; use the singleton for
  genuinely global services (debug flag, "current scene" convenience).
- **The scene pointer is non-owning.** `loadScene` stores a raw pointer; the
  caller must guarantee the `Scene` outlives its registration. There is no
  destructor logic that clears `_scene`, so a dangling pointer is possible if the
  scene is destroyed while still registered.
- **No scene loaded means safe failure.** `createGameObject` returns `nullptr`
  (never crashes) when `loadScene` has not been called; `getLoadedScene` also
  returns `nullptr`. Always null-check callers.
- **Non-copyable and non-movable.** Copy and move operations are deleted, so the
  singleton cannot be duplicated or relocated. The constructor is private,
  enforcing single-instance access via `instance()`.
- **Debug mode defaults to `true`.** Collider/debug overlays are visible until
  explicitly turned off. `Runtime` uses this flag to gate
  `RenderSystem::drawColliders`.
- **One scene at a time.** `World` holds a single `Scene*`. Loading a new scene
  simply overwrites the pointer; the previous scene is not destroyed or cleaned
  up by `World` (ownership is elsewhere).
- **`World` is not thread-safe for writes.** `setDebugModeOn` / `loadScene` are
  plain assignments with no synchronization. In the current single-threaded loop
  this is fine; do not mutate these from multiple threads without external
  synchronization.