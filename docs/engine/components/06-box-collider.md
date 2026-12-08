### 4.3 `bool overlapsBox(const BoxCollider& other) const`

AABB-vs-AABB test: returns `true` if the two boxes overlap on both axes
(they are *not* separated on either axis).

**Example:**

```cpp
// Two boxes checked directly (both centered on their Transforms).
aurora::BoxCollider a(entityA, 50.0f, 50.0f);
aurora::BoxCollider b(entityB, 40.0f, 40.0f);

if (a.overlapsBox(b)) {
    // The two AABBs intersect.
}
```

### 4.4 `bool overlapsCircle(const CircleCollider& other) const`

Box-vs-circle test using the "clamp circle center to box" method:
clamp the circle's center to the box bounds to get the closest point, then
compare squared distance against the radius squared (no `sqrt`). This is the
**canonical** implementation that `CircleCollider::overlapsBox()` delegates to.

**Example:**

```cpp
aurora::BoxCollider box(entityBox, 80.0f, 40.0f);
aurora::CircleCollider ball(entityBall, 12.0f); // radius 12

if (box.overlapsCircle(ball)) {
    // The circle touches or overlaps the box.
}
```

### 4.5 `float getWidth() const` / `float getHeight() const`

Read the configured full extents of the box.

**Example:**

```cpp
float w = box->getWidth();
float h = box->getHeight();
// e.g. use for debug drawing or layout math
```

## 5. Notes and edge cases

- **Centered, no offset.** The box is always centered on the owner's
  `Transform`; there is no per-axis offset yet.
- **Full extents.** `width`/`height` are the total size, not half-extents. The
  code halves them internally when computing bounds.
- **Y-down convention.** "Top" is the smaller Y; AABB checks account for this in
  their comments and ordering.
- **Single source for box-vs-circle.** Do not reimplement the formula in
  `CircleCollider`; it delegates here to avoid divergence.
- **Null-safe.** If either `transform_` is null, `overlapsBox` returns `false`
  and `overlapsCircle` guards on its own `transform_`.
```

---

# `docs/sdk/components/07-circle-collider.md`

```markdown docs/sdk/components/07-circle-collider.md
# CircleCollider

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [CircleCollider(GameObject* owner, float radius)](#41-circlecollidergameobject-owner-float-radius)
   - [float getX() const / float getY() const](#42-float-getx-const--float-gety-const)
   - [float getRadius() const](#43-float-getradius-const)
   - [bool overlaps(const Collider& other) const](#44-bool-overlapsconst-collider-other-const)
   - [bool overlapsCircle(const CircleCollider& other) const](#45-bool-overlapscircleconst-circlecollider-other-const)
   - [bool overlapsBox(const BoxCollider& other) const](#46-bool-overlapsboxthe-boxcollider-other-const)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`CircleCollider` is a **circle** collider centered on the owner's `Transform`.
It stores only a `radius`.

It lives in `aurora/sdk/components/colliders/circle_collider.h`.

## 2. Purpose

`CircleCollider` provides:

- Circle-vs-circle collision via `overlapsCircle()` (squared-distance test, no
  `sqrt`).
- Circle-vs-box collision via `overlapsBox()`, which **delegates** to
  `BoxCollider::overlapsCircle(*this)` so the box/circle geometry lives in exactly
  one place and results are consistent by construction.
- World-space accessors (`getX`, `getY`, `getRadius`) used by the box formula.

It stores no position (center comes from the `Transform`).

## 3. How to use it

Attach it to an entity with a `Transform`, set the radius, and let the physics
system compare it against others (or call `overlaps` directly).

### Example: a circular ball collider

```cpp
aurora::GameObject* ball = scene->createGameObject("Ball");
auto* circle = ball->addComponent<aurora::CircleCollider>(12.0f); // radius 12
// Centered on the ball's Transform, no offset.
```

## 4. API Reference

### 4.1 `CircleCollider(GameObject* owner, float radius)`

Creates a circle collider with the given radius, centered on the owner's
Transform.

**Example:**

```cpp
auto* circle = entity->addComponent<aurora::CircleCollider>(16.0f);
```

### 4.2 `float getX() const` / `float getY() const`

Return the world-space center of the circle (read from the owner's `Transform`).
If no `Transform` is available they return `0.0f` to keep callers' math defined
(overlap methods already guard internally).

**Example:**

```cpp
float cx = circle->getX();
float cy = circle->getY();
```

### 4.3 `float getRadius() const`

Returns the circle radius.

**Example:**

```cpp
float r = circle->getRadius();
```

### 4.4 `bool overlaps(const Collider& other) const`

Double-dispatch entry point. Forwards to `other.overlapsCircle(*this)` so the
*other* collider decides the geometry.

**Example:**

```cpp
bool hit = ballCircle->overlaps(*someOtherCollider);
```

### 4.5 `bool overlapsCircle(const CircleCollider& other) const`

Circle-vs-circle test: compares squared distance between centers against the
square of the summed radii (no `sqrt`).

**Example:**

```cpp
aurora::CircleCollider a(entityA, 10.0f);
aurora::CircleCollider b(entityB, 15.0f);

if (a.overlapsCircle(b)) {
    // The two circles intersect.
}
```

### 4.6 `bool overlapsBox(const BoxCollider& other) const`

Circle-vs-box test that **delegates** to `other.overlapsCircle(*this)`. The actual
math lives in `BoxCollider`, so this simply swaps the operand order to reuse it.

**Example:**

```cpp
aurora::CircleCollider ball(entityBall, 12.0f);
aurora::BoxCollider wall(entityWall, 200.0f, 16.0f);

if (ball.overlapsBox(wall)) {
    // The ball touches the wall (delegated to BoxCollider::overlapsCircle).
}
```

## 5. Notes and edge cases

- **No own position.** Center always comes from `Transform` via `getX/getY`.
- **Single source for box-vs-circle.** Never reimplement the geometry here; it
  delegates to `BoxCollider` for consistency.
- **Radius only.** No ellipse/scale handling yet; it is a true circle.
- **Null-safe.** Overlap methods return `false` when a required `transform_` is
  missing; `getX/getY` fall back to `0.0f`.
```

---

# `docs/sdk/components/08-custom-behaviour.md`

```markdown docs/sdk/components/08-custom-behaviour.md
# CustomBehaviour

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [Using Component::Component](#41-using-componentcomponent)
   - [GameObject* gameObject() const](#42-gameobject-gameobject-const)
   - [Transform* transform() const](#43-transform-transform-const)
   - [IInput* input() const](#44-iinput-input-const)
   - [Lifecycle hooks (inherited)](#45-lifecycle-hooks-inherited)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`CustomBehaviour` is the **base class for user game logic** — movement, AI,
mechanics, rules. It derives from `Component` and adds three convenience helpers,
but it does **not** change the update pipeline.

It lives in `aurora/sdk/components/behaviour/custom_behaviour.h`.

## 2. Purpose

`CustomBehaviour` exists to:

- Act as a **semantic marker**: "this is gameplay code", separating engine
  components (`Transform`, `SpriteRender`, `Collider`) from user behavior.
- Provide **tiny helpers** (`gameObject()`, `transform()`, `input()`) so
  behaviors avoid repeating owner/component boilerplate. They are inline and add
  no symbols to the binary, keeping a future SDK DLL ABI small and stable.
- Keep the helpers **here, not in `Component`**, so the engine foundation stays
  decoupled from `Transform`/`GameObject`/`IInput`.

Note: `GameObject::update` already calls `Component::onUpdate(dt)`, and
`addComponent` already calls `Component::onInit()`. So a subclass only overrides
the hooks it needs.

## 3. How to use it

Derive from `CustomBehaviour`, inherit its constructor with
`using CustomBehaviour::CustomBehaviour;`, and override `onInit` / `onUpdate` /
`onFixedUpdate` / `onCollisionEnter` as needed.

### Example: a paddle that follows input

```cpp
#include "components/behaviour/custom_behaviour.h"
#include "systems/input/IInput.h"

class PaddleMotor : public aurora::CustomBehaviour {
public:
    using CustomBehaviour::CustomBehaviour;   // inherit ctor(GameObject*)

    void onUpdate(float dt) override {
        aurora::IInput* in = input();
        if (in == nullptr) return;

        aurora::Transform* t = transform();
        if (t == nullptr) return;

        float dir = 0.0f;
        if (in->isKeyDown(aurora::Key::Left))  dir -= 1.0f;
        if (in->isKeyDown(aurora::Key::Right)) dir += 1.0f;

        t->setX(t->getX() + dir * speed_ * dt);   // framerate-independent
    }

private:
    float speed_ = 400.0f;
};
```

## 4. API Reference

### 4.1 `using Component::Component;`

Inherits the `Component(GameObject*)` constructor. The owner is injected by
`GameObject::addComponent`, so subclasses never pass it manually.

**Example:**

```cpp
class Jump : public aurora::CustomBehaviour {
public:
    using CustomBehaviour::CustomBehaviour;   // constructor inherited, owner injected
    // ...
};
```

### 4.2 `GameObject* gameObject() const`

Alias for `getOwner()`. Reads naturally as "my GameObject" inside gameplay code.

**Example:**

```cpp
void onInit() override {
    gameObject()->setName("Player");   // access the owning entity by alias
}
```

### 4.3 `Transform* transform() const`

Shortcut to the owner's `Transform`. Every Scene-created entity has one, so this
is expected non-null; it returns `nullptr` only for manually built objects that
skipped `Transform` (matching `getComponent<T>()`).

**Example:**

```cpp
void onUpdate(float dt) override {
    aurora::Transform* t = transform();
    if (t != nullptr) {
        t->setY(t->getY() - climbSpeed_ * dt);
    }
}

private:
    float climbSpeed_ = 50.0f;
```

### 4.4 `IInput* input() const`

Shortcut to the input system injected by the Scene. Returns `nullptr` if the
object was built outside a `Scene` or input was not provided, so guard before use.

**Example:**

```cpp
void onUpdate(float /*dt*/) override {
    if (aurora::IInput* in = input()) {
        if (in->isKeyDown(aurora::Key::Space)) {
            // jump
        }
    }
}
```

### 4.5 Lifecycle hooks (inherited)

All hooks come from `Component`. Override only what you need:

```cpp
class Example : public aurora::CustomBehaviour {
public:
    using CustomBehaviour::CustomBehaviour;

    void onInit() override { /* one-time setup */ }
    void onUpdate(float dt) override { /* per-frame logic */ }
    void onFixedUpdate(float fixedDt) override { /* physics step */ }
    void onCollisionEnter(aurora::Component& other) override { /* collision reaction */ }
};
```

## 5. Notes and edge cases

- **No new pipeline.** It adds no machinery; it only provides helpers. Gameplay
  runs through the standard `Component` hooks.
- **Guard `input()`.** It can be null outside a Scene; always check before use.
- **`transform()` can be null** only for manually built objects without a
  `Transform`; Scene-created objects always have one.
- **Keep helpers inline.** They intentionally stay in the header to avoid adding
  symbols to the binary (ABI stability).
- **Register behaviors** with `AURORA_REGISTER_COMPONENT` if they need to be
  created by string name (e.g. from level data). See the ComponentRegistry doc.
```

---

# `docs/sdk/components/09-component-registry.md`

```markdown docs/sdk/components/09-component-registry.md
# ComponentRegistry

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [using Factory](#41-using-factory)
   - [static ComponentRegistry& instance()](#42-static-componentregistry-instance)
   - [void registerFactory(const std::string& name, Factory factory)](#43-void-registerfactoryconst-stdstring-name-factory-factory)
   - [std::unique_ptr<Component> create(const std::string& name, GameObject* owner) const](#44-stdunique_ptrcomponent-createstdstring-name-gameobject-owner-const)
   - [bool has(const std::string& name) const](#45-bool-hasconst-stdstring-name-const)
   - [std::vector<std::string> getRegisteredNames() const](#46-stdvectorstring-getregisterednames-const)
   - [AURORA_REGISTER_COMPONENT(name, type) macro](#47-aurora_register_componentname-type-macro)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`ComponentRegistry` is a **name → factory map** that allows components to be
created **by string at runtime** (e.g. from JSON level files) instead of by
concrete type at compile time. It is a process-wide singleton.

It lives in `aurora/sdk/components/registry/component_registry.h`.

## 2. Purpose

`ComponentRegistry` is the mechanism that lets **game code self-register**: the
developer drops a `.cpp` in `examples/<game>/code/`, adds **one** macro line, and
never touches `main.cpp` or the `Runtime`. `build.py` already compiles every
`.cpp` under that folder, so the registration runs before `main()`.

Key design choices:

- **Function-local singleton** avoids the static initialization order fiasco:
  every call to `instance()` returns a fully constructed registry.
- **Factory signature matches `addComponent<T>()`**: the owner `GameObject*` is
  always injected by the caller (the GameObject itself), never by game code.
- **Duplicate names are rejected** (first registration kept) with a one-time
  warning, instead of silently overriding.

## 3. How to use it

Register your component once (usually via the `AURORA_REGISTER_COMPONENT` macro),
then create instances by string — directly or from level data loaded by the
`Runtime`/`Scene`.

### Example: registering and creating a component by name

```cpp
// In MyBehaviour.cpp (compiled by build.py):
#include "components/registry/component_registry.h"
#include "components/behaviour/custom_behaviour.h"

class MyBehaviour : public aurora::CustomBehaviour {
public:
    using CustomBehaviour::CustomBehaviour;
};

// Self-register at startup (before main()).
AURORA_REGISTER_COMPONENT("MyBehaviour", MyBehaviour)
```

```cpp
// Later, elsewhere: create by string.
aurora::GameObject* entity = /* ... */;
auto comp = aurora::ComponentRegistry::instance().create("MyBehaviour", entity);
if (comp) {
    entity->addExistingComponent(std::move(comp)); // attach it to the entity
}
```

## 4. API Reference

### 4.1 `using Factory`

Function type that builds a fresh component bound to `owner`:
`std::function<std::unique_ptr<Component>(GameObject* owner)>`.
Returns `nullptr`'s equivalent (empty) if the name is not registered.

**Example:**

```cpp
aurora::ComponentRegistry::Factory f =
    [](aurora::GameObject* owner) -> std::unique_ptr<aurora::Component> {
        return std::make_unique<MyBehaviour>(owner);
    };
```

### 4.2 `static ComponentRegistry& instance()`

Returns the one global registry. Function-local static, so thread-safe in C++11+
and created on first use.

**Example:**

```cpp
auto& reg = aurora::ComponentRegistry::instance();
```

### 4.3 `void registerFactory(const std::string& name, Factory factory)`

Registers `factory` under `name`. If `name` is already taken, the existing
factory is kept and a warning is printed once (safer than a silent override).

**Example:**

```cpp
aurora::ComponentRegistry::instance().registerFactory(
    "Health",
    [](aurora::GameObject* owner) -> std::unique_ptr<aurora::Component> {
        return std::make_unique<Health>(owner);
    });
```

### 4.4 `std::unique_ptr<Component> create(const std::string& name, GameObject* owner) const`

Creates the component registered under `name`, or returns `nullptr` if absent.
The caller owns the returned `unique_ptr` (typically moved into a GameObject).

**Example:**

```cpp
auto comp = aurora::ComponentRegistry::instance().create("Health", entity);
if (comp != nullptr) {
    // attach it
} else {
    // unknown name: decide how to react (log, skip, default component)
}
```

### 4.5 `bool has(const std::string& name) const`

Returns `true` if a factory is registered under `name`.

**Example:**

```cpp
if (aurora::ComponentRegistry::instance().has("Health")) {
    // safe to create "Health"
}
```

### 4.6 `std::vector<std::string> getRegisteredNames() const`

Returns all registered component names (useful for debugging, editor listings, or
validating a level file's component names).

**Example:**

```cpp
for (const std::string& name :
     aurora::ComponentRegistry::instance().getRegisteredNames()) {
    // e.g. print available components
}
```

### 4.7 `AURORA_REGISTER_COMPONENT(name, type)` macro

Self-registers `type` in the global registry under the string `name`. It expands
into a file-scope static object whose constructor registers the factory at program
startup (before `main()`). Place it at the bottom of the component's `.cpp`.

**Example:**

```cpp
// At the bottom of PaddleMotor.cpp:
AURORA_REGISTER_COMPONENT("PaddleMotor", PaddleMotor)
```

## 5. Notes and edge cases

- **Link-time requirement.** Because `build.py` passes every `.cpp` directly to
  the linker, the translation unit is always linked, so the registration
  constructor always runs. If the engine ever switches to per-module static `.a`
  libraries, those must be linked with `--whole-archive` or an explicit anchor to
  keep the registration alive.
- **First registration wins.** Duplicate names log a warning and keep the first
  factory; two files registering the same name is almost always a copy/paste bug.
- **Owner always injected.** Never pass an owner from game code; the macro's
  factory receives it from the caller.
- **No copy/move.** It is a process-wide singleton; copying is deleted.
- **Creation is stringly-typed.** Validate names (e.g. with `has`) when loading
  from external data to fail gracefully on typos.