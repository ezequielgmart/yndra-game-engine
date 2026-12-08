# Component (Base Class)

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [Component(GameObject* owner)](#41-componentgameobject-owner)
   - [virtual ~Component()](#42-virtual-component)
   - [virtual void onInit()](#43-virtual-void-oninit)
   - [virtual void onUpdate(float dt)](#44-virtual-void-onupdatefloat-dt)
   - [virtual void onFixedUpdate(float fixedDt)](#45-virtual-void-onfixedupdatefloat-fixeddt)
   - [virtual void onCollisionEnter(Component& other)](#46-virtual-void-oncollisionentercomponent-other)
   - [GameObject* getOwner() const](#47-gameobject-getowner-const)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`Component` is the **abstract base class** for every component in the Aurora SDK.
A component is a small, focused object that attaches to a `GameObject` and adds
one piece of behavior or data to it (position, velocity, a sprite, a collider,
custom game logic, etc.).

Every built-in engine component (`Transform`, `Body2D`, `SpriteRender`,
`Collider`, `CustomBehaviour`, ...) derives from `Component`.

It lives in `aurora/sdk/components/component_base.h` and is declared inside the
`aurora` namespace.

## 2. Purpose

`Component` exists to answer three questions in a single, uniform way:

- **Who owns this component?** Every component knows its `GameObject* owner_`
  (injected at construction, never set by hand).
- **When is it called?** It defines four lifecycle hooks that the engine invokes
  at precise moments (`onInit`, `onUpdate`, `onFixedUpdate`, `onCollisionEnter`).
- **How does it participate in collisions?** It provides a single,
  system-controlled notification hook instead of a subscriptions system.

Because all components share this contract, `GameObject` can store them
uniformly (as `unique_ptr<Component>`), call their hooks polymorphically, and
`ComponentRegistry` can create them by string name at runtime.

## 3. How to use it

You almost never instantiate `Component` directly. You **derive** from it and
override only the hooks you need. All hooks have empty default implementations,
so an unneeded hook can simply be ignored.

The golden rule is:

> The `GameObject*` owner is **always injected by the engine** (through
> `GameObject::addComponent<T>()` or `ComponentRegistry::create()`).
> Never pass an owner manually from game code.

### Example: deriving a custom component

```cpp
#include "components/component_base.h"
#include "components/transform/transform.h"

namespace aurora {

// A component that moves its owner to the right, framerate-independently.
class DriftRight : public Component {
public:
    using Component::Component;   // inherit the Component(GameObject*) constructor

    void onUpdate(float dt) override {
        // 'dt' is the delta time in seconds. Multiplying by dt keeps the motion
        // independent of how many frames per second the game runs at.
        auto* t = getOwner()->getComponent<Transform>();
        if (t != nullptr) {
            t->setX(t->getX() + 120.0f * dt);   // 120 world units per second
        }
    }
};

} // namespace aurora
```

## 4. API Reference

### 4.1 `Component(GameObject* owner)`

Builds a component bound to `owner`. The constructor is `explicit` on purpose:
it prevents C++ from silently converting a `GameObject*` into a `Component`.

**Example:**

```cpp
// The engine does this for you via addComponent<T>(), but conceptually:
aurora::Transform* t = new aurora::Transform(ownerGameObject); // ownerGameObject is a GameObject*
```

### 4.2 `virtual ~Component()`

Virtual destructor (`= default`). Required because components are destroyed
through a `Component*` base pointer held by the owning `GameObject`'s component
map. Without it, derived destructors would never run.

**Example:**

```cpp
// GameObject stores std::unique_ptr<Component>. Deleting through the base pointer
// must correctly destroy the derived object, which this virtual dtor guarantees:
std::unique_ptr<aurora::Component> c = std::make_unique<aurora::Transform>(owner);
c.reset();   // ~Transform() runs correctly thanks to the virtual destructor
```

### 4.3 `virtual void onInit()`

Called **once** by `GameObject::addComponent`, immediately after the component is
constructed and wired to its owner. Use it for one-time setup (caching sibling
components, initializing state that needs the owner).

Default implementation: empty (no-op).

**Example:**

```cpp
class Health : public aurora::Component {
public:
    using Component::Component;

    void onInit() override {
        // Cache a sibling component once instead of looking it up every frame.
        sprite_ = getOwner()->getComponent<aurora::SpriteRender>();
    }

private:
    aurora::SpriteRender* sprite_{nullptr};
};
```

### 4.4 `virtual void onUpdate(float dt)`

Called **every frame** by the game loop. `dt` is the delta time (seconds since
the previous frame). Use it for per-frame logic that does not need fixed
timesteps (input reading, animation, UI, AI decisions).

Default implementation: empty (no-op).

**Example:**

```cpp
class Spinner : public aurora::Component {
public:
    using Component::Component;

    void onUpdate(float dt) override {
        auto* t = getOwner()->getComponent<aurora::Transform>();
        if (t != nullptr) {
            // Rotate 90 degrees per second.
            t->setRotation(t->getRotation() + 90.0f * dt);
        }
    }
};
```

### 4.5 `virtual void onFixedUpdate(float fixedDt)`

Called **once per fixed timestep** by the fixed loop (NOT by `onUpdate`).
`fixedDt` is always the same value, which guarantees deterministic, framerate-
independent physics. Use it for physics integration and anything that must be
reproducible.

Default implementation: empty (no-op).

**Example:**

```cpp
class Gravity : public aurora::Component {
public:
    using Component::Component;

    void onFixedUpdate(float fixedDt) override {
        auto* t = getOwner()->getComponent<aurora::Transform>();
        if (t != nullptr) {
            // Apply a constant downward acceleration integrated over a fixed step.
            velocityY_ += 980.0f * fixedDt;          // gravity in units/sec^2
            t->setY(t->getY() + velocityY_ * fixedDt);
        }
    }

private:
    float velocityY_{0.0f};
};
```

### 4.6 `virtual void onCollisionEnter(Component& other)`

A hook that notifies a component that it has collided with another component's
owner. Only the two involved parties receive the call, in a predictable order
controlled by the physics system (not by any subscription order).

You receive the **other `Component&`**, not the other `GameObject&`. Call
`other.getOwner()` if you need to inspect the other entity.

Default implementation: empty (no-op). Components that should not react simply
do not override it.

**Example:**

```cpp
class Pickup : public aurora::Component {
public:
    using Component::Component;

    void onCollisionEnter(aurora::Component& other) override {
        // Detect if the other entity is the player by name.
        aurora::GameObject* otherObj = other.getOwner();
        if (otherObj != nullptr && otherObj->getName() == "Player") {
            // React: e.g. mark for destruction, increase score, play a sound, etc.
        }
    }
};
```

### 4.7 `GameObject* getOwner() const`

Returns the owning entity (the `GameObject*` injected at construction). This is
the bridge from a component back to its owner, so it can read/write other
components on the same entity.

**Example:**

```cpp
class SyncToTarget : public aurora::Component {
public:
    using Component::Component;

    void onUpdate(float /*dt*/) override {
        aurora::GameObject* me = getOwner();
        auto* t = me->getComponent<aurora::Transform>();
        if (t != nullptr && me->hasTag("Controllable")) {
            // ... use the owner here ...
        }
    }
};
```

## 5. Notes and edge cases

- **One owner per component.** A component belongs to exactly one `GameObject`.
  Reusing the same component instance across entities is not supported.
- **Hooks are optional.** You override only what you need; all others fall back
  to empty base implementations.
- **`onUpdate` vs `onFixedUpdate`.** Never run physics integration in
  `onUpdate`. Physics belongs in `onFixedUpdate` so it stays deterministic.
- **Ordering of `onCollisionEnter`.** The physics system guarantees `A` then
  `B`; do not rely on a subscription/insertion order.
- **`getOwner()` is expected non-null** when the component was created through
  the engine (`addComponent<T>()` / registry). Still, it is good practice to
  guard when building objects manually.
- **Virtual destructor is mandatory.** If you subclass and manage your own
  resources, do not forget the derived destructor runs through this virtual one.
```
