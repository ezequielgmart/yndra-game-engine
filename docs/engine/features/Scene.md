# Scene (Game Object Container & Dispatcher)

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [Scene::Scene()](#41-scenescene)
   - [Scene::~Scene()](#42-scenescene-1)
   - [void setInput(IInput* input)](#43-void-setinputiinput-input)
   - [GameObject* createGameObject(const std::string& name, float x = 0.0f, float y = 0.0f)](#44-gameobject-creategameobjectconst-stdstring-name-float-x--00f-float-y--00f)
   - [GameObject* findById(int id) const](#45-gameobject-findbyidint-id-const)
   - [GameObject* findByName(std::string name) const](#46-gameobject-findbynamestdstring-name-const)
   - [std::size_t getObjectCount() const](#47-stdsize_t-getobjectcount-const)
   - [void update(float dt)](#48-void-updatefloat-dt)
   - [void fixedUpdate(float fixedDt)](#49-void-fixedupdatefloat-fixeddt)
   - [void forEachObject(const std::function<void(GameObject*)>& fn) const](#410-void-foreachobjectconst-stdfunctionvoidgameobject-fn-const)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`Scene` is the **owner of all game objects and the dispatcher that drives them
each frame**. It owns a list of `GameObject`s, assigns them unique identities,
fans out the per-frame and per-fixed-step hooks to every object, and runs the
physics step. It is the single point through which systems traverse the world
without gaining ownership of it.

It lives in `aurora/sdk/scene/scene.h` / `.cpp` and is declared as
`class aurora::Scene`.

## 2. Purpose

`Scene` fulfills the role of **world container and update driver**:

- **Owns the objects.** It stores `GameObject`s in a
  `std::vector<std::unique_ptr<GameObject>>`, so it uniquely owns the world. It
  is **non-copyable** (unique ownership) and does not move.
- **Assigns monotonic IDs.** Every `createGameObject` call generates a fresh,
  strictly increasing `id` from a private counter that is **never reused**, even
  after an object is destroyed. IDs are controlled by the `Scene`, not the
  outside world.
- **Attaches a mandatory `Transform`.** New objects always get a `Transform`
  component (by design) and have their initial position set from `x`/`y`.
- **Injects input.** It forwards its borrowed `IInput*` into every object it
  creates, *before* any component logic can run, so components always see a valid
  input pointer when they update.
- **Drives the frame.** `update` fans the variable `dt` out to every object;
  `fixedUpdate` fans the constant `fixedDt` out (physics), then runs the physics
  step once per fixed step.
- **Exposes read-only traversal.** `forEachObject` lets systems iterate the world
  without gaining access to (or the ability to mutate) the owning vector.

## 3. How to use it

The engine creates one `Scene`, injects the input system, spawns objects, and
drives the update/fixed-update phases. Systems read the scene through
`forEachObject`. Gameplay lives in components, not in the `Scene`.

### Example: full scene lifecycle (engine-side)

```cpp
#include "scene/scene.h"

aurora::Scene scene;
scene.setInput(&input); // inject the borrowed input system

// Spawn objects (Scene owns them; returned pointers are non-owning).
aurora::GameObject* ball  = scene.createGameObject("ball", 100.0f, 120.0f);
aurora::GameObject* paddle = scene.createGameObject("paddle", 400.0f, 560.0f);

// ... attach components via ball->addComponent<...>(...), etc. ...

// Per-frame loop:
while (running) {
    const float dt = time.delta();

    // Fixed-step phase (0..N times per frame from an accumulator):
    scene.fixedUpdate(1.0f / 120.0f);

    // Variable per-frame phase:
    scene.update(dt);

    // Systems traverse read-only:
    scene.forEachObject([](aurora::GameObject* obj) {
        // read components, queue draw calls, etc.
    });
}
```

## 4. API Reference

### 4.1 `Scene::Scene()`

Constructs an empty scene with the ID counter starting at `0`, no injected
input, and a value-owned `BasicPhysicsSystem`. Defined as defaulted in the `.cpp`.

**Example:**

```cpp
aurora::Scene scene; // empty world, ready to spawn objects
```

### 4.2 `Scene::~Scene()`

Destroys the scene and, through the owning `vector`, every `GameObject` it owns
(and therefore every component). Defined as defaulted in the `.cpp`.

**Example:**

```cpp
// Automatic: destroying the Scene destroys the whole world.
```

### 4.3 `void setInput(IInput* input)`

Stores a **non-owning** pointer to the input system (may be `nullptr`). This
pointer is injected into every `GameObject` subsequently created via
`createGameObject`, so components can read input. Passing by pointer keeps it
optional and matches the non-owning style used across the engine.

**Example:**

```cpp
scene.setInput(&input);  // borrow; the engine owns the actual IInput
scene.setInput(nullptr); // no input for this scene
```

### 4.4 `GameObject* createGameObject(const std::string& name, float x = 0.0f, float y = 0.0f)`

Creates a new `GameObject` owned by the scene and returns a **raw non-owning**
pointer (the `Scene` retains ownership).

Behavior:

1. Generates a unique, strictly **monotonic** ID via `nextId_++` (never reused,
   even after destruction).
2. Allocates the `GameObject` on the heap and attaches a mandatory `Transform`
   component (by design).
3. Injects the scene's input (`setInput(input_)`) **before** any component can run
   logic — components are added later, so `getInput()` is valid by the time
   `onUpdate()` runs.
4. Sets the initial world position from `x` / `y` via the `Transform`.
5. Transfers ownership into the scene's vector.

The `x` / `y` default to `0.0f`, so an object can be created without a position
and placed later via its `Transform`.

**Example:**

```cpp
// Create at (100, 120) with the Transform already positioned.
aurora::GameObject* ball = scene.createGameObject("ball", 100.0f, 120.0f);

// Create at the default origin, position it later.
aurora::GameObject* ghost = scene.createGameObject("ghost");
```

### 4.5 `GameObject* findById(int id) const`

Performs a **linear search** over the owned objects and returns a non-owning
pointer to the matching `GameObject`, or `nullptr` if none has that ID.
Complexity is `O(n)`.

**Example:**

```cpp
if (auto* obj = scene.findById(3)) {
    // found the object with id 3
}
```

### 4.6 `GameObject* findByName(std::string name) const`

Performs a **linear search** by name and returns a non-owning pointer to the
first object whose name matches, or `nullptr` if not found. Names are **not
guaranteed unique**, so if multiple objects share a name the first in creation
order is returned. The name parameter is taken by value.

**Example:**

```cpp
if (auto* paddle = scene.findByName("paddle")) {
    // found the first object named "paddle"
}
```

### 4.7 `std::size_t getObjectCount() const`

Returns the number of live objects currently owned by the scene. Useful for
tests and debugging.

**Example:**

```cpp
std::size_t n = scene.getObjectCount(); // e.g. 21 bricks + ball + paddle
```

### 4.8 `void update(float dt)`

Advances the whole scene by one **variable** frame. It is a single linear pass
that calls `GameObject::update(dt)` on every object, which in turn fans `dt` out
to each component's `onUpdate(dt)`.

**Example:**

```cpp
scene.update(dt); // per-frame phase -> every component's onUpdate(dt)
```

### 4.9 `void fixedUpdate(float fixedDt)`

Advances the whole scene by one **fixed** step, in two phases:

1. **Integrate:** calls `GameObject::fixedUpdate(fixedDt)` on every object, which
   drives each component's `onFixedUpdate(fixedDt)` (e.g. `Body2D` integrating
   velocity into the `Transform`).
2. **Resolve:** runs the internal `BasicPhysicsSystem::step(*this)` **after** all
   positions are integrated, so collision detection and resolution use this
   step's final positions (avoiding tunneling between steps).

It is called `0..N` times per frame by `Runtime`'s accumulator, **always with the
same `fixedDt`**, so physics is deterministic and framerate-independent.

**Example:**

```cpp
// Driven by a fixed-timestep accumulator in the engine loop:
scene.fixedUpdate(1.0f / 120.0f); // physics step -> onFixedUpdate + collision resolve
```

### 4.10 `void forEachObject(const std::function<void(GameObject*)>& fn) const`

Invokes `fn` **once per live `GameObject`, in creation order**. Systems (render,
collision, …) use this to traverse the scene **without gaining access to the
owning vector**. The `GameObject*` passed to `fn` is **non-owning** and valid
only during the call.

Because iteration is read-only over the owning container, systems **cannot add or
remove entities mid-iteration** — structural changes must go through the `Scene`.

**Example:**

```cpp
scene.forEachObject([](aurora::GameObject* obj) {
    if (auto* sprite = obj->getComponent<aurora::Sprite>()) {
        // queue a draw call; do NOT destroy obj here
    }
});
```

## 5. Notes and edge cases

- **Returned pointers are non-owning.** `createGameObject`, `findById`,
  `findByName`, and the pointer passed to `forEachObject` are all non-owning. The
  `Scene` owns every object; do not `delete` them.
- **IDs are monotonic and never reused.** `nextId_` only increases and has no
  public setter. Destroying an object does **not** recycle its ID (though this
  version exposes no public destroy method — structural removal is not part of the
  current API).
- **`Transform` is mandatory.** Every object created by the scene already has a
  `Transform`; do not add a second one (adding a same-type component replaces the
  existing one per `GameObject`'s one-component-per-type rule).
- **Input is injected at creation.** Because `setInput(input_)` runs during
  `createGameObject`, changing `scene.setInput(...)` *after* objects exist does
  **not** retroactively update existing objects. Inject input before spawning, or
  expect `getInput()` on pre-existing objects to keep the old (possibly `nullptr`)
  value.
- **`findByName` is first-match and non-unique.** Names are not enforced unique;
  the first matching object in creation order is returned. Use IDs when you need
  an unambiguous reference.
- **`fixedUpdate` ordering is a contract.** Integration of all objects happens
  first, then collision resolution. Do not run collision detection inside the
  integration loop — positioning must settle before contacts are resolved.
- **`update` vs `fixedUpdate` drive different hooks.** `update` → `onUpdate`
  (per-frame, variable `dt`); `fixedUpdate` → `onFixedUpdate` (physics, constant
  `fixedDt`). Put physics in the fixed path to stay deterministic;
  put input/UI/game logic in the variable path.
- **No copy, no move.** The scene is non-copyable (unique ownership) and not
  moved; create it in place and pass it by reference/pointer.
- **Structural changes go through the scene.** `forEachObject` intentionally
  exposes no owning access; systems must not add/remove objects while iterating.
- **`findById` / `findByName` are `O(n)`.** Fine for this engine's small scenes;
  if you need frequent lookups at scale, add an ID index inside `Scene`.