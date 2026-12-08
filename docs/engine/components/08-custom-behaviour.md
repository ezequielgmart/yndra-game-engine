# CustomBehaviour

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [using Component::Component](#41-using-componentcomponent)
   - [GameObject* gameObject() const](#42-gameobject-gameobject-const)
   - [Transform* transform() const](#43-transform-transform-const)
   - [IInput* input() const](#44-iinput-input-const)
   - [Lifecycle hooks (inherited)](#45-lifecycle-hooks-inherited)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`CustomBehaviour` is the **base class for user game logic** — movement, AI,
mechanics, rules. It derives from `Component` and adds three small convenience
helpers (`gameObject()`, `transform()`, `input()`), but it does **not** add
anything to the update pipeline.

It lives in `aurora/sdk/components/behaviour/custom_behaviour.h` and is declared
inside the `aurora` namespace.

## 2. Purpose

`CustomBehaviour` exists to:

- Act as a **semantic marker**: "this is gameplay code", clearly separating
  engine components (`Transform`, `SpriteRender`, `Collider`) from user behavior.
- Provide **tiny helpers** so behaviors do not repeat owner/component boilerplate.
  All helpers are `inline` and add **no symbols** to the binary, keeping a future
  SDK DLL ABI small and stable.
- Keep the helpers **here, not in `Component`**, so the engine's foundation stays
  decoupled from `Transform`/`GameObject`/`IInput`. Only gameplay code needs them.

Importantly, it inherits the standard lifecycle **without changes**:
`GameObject::addComponent` calls `Component::onInit()` once, and
`GameObject::update` / `fixedUpdate` call `Component::onUpdate(dt)` /
`Component::onFixedUpdate(fixedDt)` every frame/step. A subclass therefore only
overrides the hooks it actually needs.

## 3. How to use it

Derive from `CustomBehaviour`, inherit its constructor with
`using CustomBehaviour::CustomBehaviour;` (so the `GameObject*` owner is injected
automatically), and override the hooks you need.

### Example: a paddle that follows keyboard input

```cpp
#include "components/behaviour/custom_behaviour.h"
#include "components/transform/transform.h"
#include "systems/input/IInput.h"

class PaddleMotor : public aurora::CustomBehaviour {
public:
    using CustomBehaviour::CustomBehaviour;   // inherit ctor(GameObject* owner)

    void onUpdate(float dt) override {
        aurora::IInput* in = input();          // may be null outside a Scene
        if (in == nullptr) return;

        aurora::Transform* t = transform();     // owner's Transform
        if (t == nullptr) return;

        float dir = 0.0f;
        if (in->isKeyDown(aurora::Key::Left))  dir -= 1.0f;
        if (in->isKeyDown(aurora::Key::Right)) dir += 1.0f;

        // Move at 'speed_' units/second, framerate-independent.
        t->setX(t->getX() + dir * speed_ * dt);
    }

private:
    float speed_ = 400.0f;
};

// Register it so it can also be created by name at runtime (optional).
AURORA_REGISTER_COMPONENT("PaddleMotor", PaddleMotor)
```

## 4. API Reference

### 4.1 `using Component::Component;`

Inherits the `Component(GameObject*)` constructor. Because the owner is injected
by `GameObject::addComponent`, subclasses never pass it manually — they declare
the constructor as inherited and define only their own extra constructors if
needed.

**Example:**

```cpp
class Jump : public aurora::CustomBehaviour {
public:
    using CustomBehaviour::CustomBehaviour;   // owner injected automatically

    void onUpdate(float /*dt*/) override {
        // gameplay logic here
    }
};
```

### 4.2 `GameObject* gameObject() const`

Alias for `getOwner()`. It reads naturally as "my GameObject" inside gameplay
code. Use it whenever you need the owning entity (e.g. to read its name, id, or
fetch another component).

**Example:**

```cpp
void onInit() override {
    // Rename or tag the owning entity using the semantic alias.
    gameObject()->setName("Player");
}
```

### 4.3 `Transform* transform() const`

Shortcut to the owner's `Transform`. Every entity created through the `Scene` has
one by design, so this is expected to be non-null. It returns `nullptr` only for
manually built objects that skipped `Transform` (matching the
`getComponent<T>()` contract), so guard before using it.

**Example:**

```cpp
void onUpdate(float dt) override {
    if (aurora::Transform* t = transform()) {
        t->setY(t->getY() - climbSpeed_ * dt);   // move up over time
    }
}

private:
    float climbSpeed_ = 50.0f;
```

### 4.4 `IInput* input() const`

Shortcut to the input system injected by the `Scene`. Returns `nullptr` if the
object was built outside a `Scene` or input was not provided, so always guard
before use.

**Example:**

```cpp
void onUpdate(float /*dt*/) override {
    if (aurora::IInput* in = input()) {
        if (in->isKeyDown(aurora::Key::Space)) {
            // trigger a jump
        }
    }
}
```

### 4.5 `Lifecycle hooks (inherited)`

All hooks come from `Component`. Override only the ones you need; the rest fall
back to empty base implementations.

```cpp
class Example : public aurora::CustomBehaviour {
public:
    using CustomBehaviour::CustomBehaviour;

    void onInit() override {
        // One-time setup; the owner is already wired at this point.
    }
    void onUpdate(float dt) override {
        // Per-frame logic; use dt to stay framerate-independent.
    }
    void onFixedUpdate(float fixedDt) override {
        // Deterministic physics step; use for integration/forces.
    }
    void onCollisionEnter(aurora::Component& other) override {
        // React to a collision; other.getOwner() reaches the other entity.
    }
};
```

## 5. Notes and edge cases

- **No new pipeline.** `CustomBehaviour` adds no machinery; gameplay runs through
  the standard `Component` hooks (`onInit`, `onUpdate`, `onFixedUpdate`,
  `onCollisionEnter`).
- **Always guard `input()`.** It can be `nullptr` outside a `Scene`; check before
  dereferencing.
- **`transform()` can be null** only for manually built objects without a
  `Transform`. Scene-created entities always have one.
- **Keep helpers inline.** They live in the header on purpose to avoid adding
  symbols to the binary (ABI stability for a future SDK DLL).
- **Register behaviors if needed.** Add `AURORA_REGISTER_COMPONENT("Name", Type)`
  at the bottom of the `.cpp` if the behavior must also be created by string name
  (e.g. from level/JSON data). See the ComponentRegistry documentation.
- **Physics belongs in `onFixedUpdate`.** Do not run velocity integration in
  `onUpdate`; reserve `onUpdate` for input, AI decisions, and presentation.