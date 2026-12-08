# Collider (Abstract Base)

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [Collider(GameObject* owner)](#41-collidergameobject-owner)
   - [virtual bool overlaps(const Collider& other) const = 0](#42-virtual-bool-overlapsconst-collider-other-const--0)
   - [virtual bool overlapsBox(const BoxCollider& other) const = 0](#43-virtual-bool-overlapsboxthe-the-boxcollider-other-const--0)
   - [virtual bool overlapsCircle(const CircleCollider& other) const = 0](#44-virtual-bool-overlapscircleconst-the-circlecollider-other-const--0)
   - [protected Transform* transform_](#45-protected-transform-transform_)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`Collider` is the **abstract base class** for all 2D colliders in the SDK. It is
a `Component`, so it lives in the owning `GameObject`'s component map (added via
`addComponent<BoxCollider>()`, `addComponent<CircleCollider>()`, etc.).

Its concrete subclasses are `BoxCollider` and `CircleCollider`.

It lives in `aurora/sdk/components/colliders/collider.h` and is declared inside
the `aurora` namespace.

## 2. Purpose

`Collider` provides a **uniform collision interface** and a shared, cheap way to
read the owner's position:

- **Double dispatch entry point.** `overlaps(const Collider&)` forwards to the
  correct typed overload (`overlapsBox` / `overlapsCircle`) based on the runtime
  type of the *other* collider. This keeps the box-vs-circle geometry in exactly
  one place.
- **Cached `Transform*`** (non-owning) resolved once at construction, so position
  reads are fast and always come from the single source of truth.
- **Center-based policy.** Every collider is centered on its owner's `Transform`
  position, with no offset for now.

It intentionally does **not** store position, does **not** draw debug shapes
(that belongs to a future debug system), and has **no `isTrigger`** concept yet
(add it later only if a game needs overlap-without-resolution).

## 3. How to use it

You do **not** instantiate `Collider` directly — it is abstract. You use concrete
subclasses (`BoxCollider`, `CircleCollider`) and interact with them through the
`Collider` interface. Typically the physics system calls `a->overlaps(*b)` for a
pair of components, and then notifies the involved components via
`onCollisionEnter`.

### Example: using the abstract interface for broad collision checks

```cpp
#include "components/colliders/collider.h"

// The physics system works with base pointers so it does not need to know
// whether each collider is a box or a circle.
bool testPair(aurora::Collider* a, aurora::Collider* b) {
    if (a == nullptr || b == nullptr) return false;

    // Double dispatch: 'b' decides which shape formula applies.
    if (a->overlaps(*b)) {
        // Collision detected. The physics system would then notify the
        // involved components via Component::onCollisionEnter.
        return true;
    }
    return false;
}
```

## 4. API Reference

### 4.1 `Collider(GameObject* owner)`

Constructs the collider and caches the owner's `Transform*` in `transform_` for
fast position reads. The Scene guarantees a `Transform` exists before other
components are added, so under the normal contract `transform_` is non-null.
Callers building objects manually must guard against a null `transform_`.

**Example:**

```cpp
// A concrete subclass must forward the owner to this base constructor.
class MyCollider : public aurora::Collider {
public:
    explicit MyCollider(aurora::GameObject* owner) : Collider(owner) {}
    // ... must still implement overlaps / overlapsBox / overlapsCircle ...
};
```

### 4.2 `virtual bool overlaps(const Collider& other) const = 0`

The **double-dispatch entry point**. Compares this collider with `other` and
forwards the call to the correct typed overload based on `other`'s concrete type.
Returns `true` if the two shapes overlap.

**Example:**

```cpp
// Calling through the base interface; dispatch happens internally.
bool hit = boxColliderA->overlaps(*circleColliderB);
```

### 4.3 `virtual bool overlapsBox(const BoxCollider& other) const = 0`

Shape-specific test: **this collider vs. a box**. Every concrete collider
implements it. `BoxCollider` and `CircleCollider` both provide their own
implementation.

**Example:**

```cpp
// Test this collider directly against a known box collider.
bool hit = someCollider->overlapsBox(*box);
```

### 4.4 `virtual bool overlapsCircle(const CircleCollider& other) const = 0`

Shape-specific test: **this collider vs. a circle**. Every concrete collider
implements it.

**Example:**

```cpp
// Test this collider directly against a known circle collider.
bool hit = someCollider->overlapsCircle(*circle);
```

### 4.5 `protected Transform* transform_`

Cached, **non-owning** pointer to the owner's `Transform` (the single source of
truth for position). It is `protected`, so only subclasses use it to read the
world position — and they must never delete it. Subclasses should still null-check
it before use in case the object was built manually without a `Transform`.

**Example:**

```cpp
// Inside a concrete collider's method:
bool myOverlapLogic() const {
    if (transform_ == nullptr) return false;   // safety guard
    const float cx = transform_->getX();
    const float cy = transform_->getY();
    // ... use cx/cy for geometry ...
    return false;
}
```

## 5. Notes and edge cases

- **Rule of double dispatch.** Always call `overlaps()` on one collider with the
  other as argument; the *other* collider decides which shape formula applies.
  This is what keeps box-vs-circle math in a single place (`BoxCollider`).
- **No own position.** Never cache `x/y` in a collider; always read from
  `transform_` so collisions track the entity's real position.
- **Centered, no offset.** Every collider is centered on the `Transform`; there
  is no per-collider offset yet.
- **No trigger / no debug render.** Left out by design. They can be added later
  without breaking this interface.
- **Abstract.** `Collider` cannot be instantiated directly; use `BoxCollider` or
  `CircleCollider`, or derive your own and implement all three virtual methods.
- **`transform_` may be null** only for manually built objects that skipped a
  `Transform`; overlap methods should handle that gracefully (return `false`).