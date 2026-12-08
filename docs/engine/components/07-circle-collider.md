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
   - [bool overlapsCircle(const CircleCollider& other) const](#45-bool-overlapscircleconst-the-circlecollider-other-const)
   - [bool overlapsBox(const BoxCollider& other) const](#46-bool-overlapsboxconst-the-boxcollider-other-const)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`CircleCollider` is a **circle-shaped** collider centered on the owner's
`Transform`. It stores only a `radius`; the center comes from the `Transform`
(single source of truth).

It lives in `aurora/sdk/components/colliders/circle_collider.h`, derives from
`Collider`, and is declared inside the `aurora` namespace.

## 2. Purpose

`CircleCollider` provides:

- **Circle-vs-circle** collision via `overlapsCircle()`, using a squared-distance
  test (no `sqrt`).
- **Circle-vs-box** collision via `overlapsBox()`, which **delegates** to
  `BoxCollider::overlapsCircle(*this)`. The actual geometry lives in exactly one
  place (`BoxCollider`), so circle-vs-box and box-vs-circle results are
  consistent by construction.
- **World-space accessors** (`getX`, `getY`, `getRadius`) used by the box formula.

It stores no position: the center always comes from the `Transform`.

## 3. How to use it

Attach it to an entity that has a `Transform`, set the radius, and either let the
physics system compare it against other colliders or call `overlaps` directly.

### Example: a circular ball collider

```cpp
#include "components/colliders/circle_collider.h"

aurora::GameObject* ball = scene->createGameObject("Ball");

// The circle is centered on the ball's Transform, with radius 12.
auto* circle = ball->addComponent<aurora::CircleCollider>(12.0f);

// From here the physics system can test it against boxes and other circles.
```

## 4. API Reference

### 4.1 `CircleCollider(GameObject* owner, float radius)`

Creates the collider with the given `radius`, centered on the owner's `Transform`.
The owner's `Transform*` is cached by the `Collider` base constructor.

**Example:**

```cpp
// Radius 16 circle on this entity.
auto* circle = entity->addComponent<aurora::CircleCollider>(16.0f);
```

### 4.2 `float getX() const` / `float getY() const`

Return the **world-space center** of the circle, read from the owner's
`Transform`. If no `Transform` is available they return `0.0f` so the caller's
math stays well-defined (the overlap methods already guard internally).

**Example:**

```cpp
const float cx = circle->getX();
const float cy = circle->getY();
// e.g. compute a distance to another point for custom logic.
```

### 4.3 `float getRadius() const`

Returns the circle's radius.

**Example:**

```cpp
const float r = circle->getRadius();
// e.g. use it to clamp the ball inside the play area.
```

### 4.4 `bool overlaps(const Collider& other) const`

The double-dispatch entry point. Forwards to `other.overlapsCircle(*this)` so the
*other* collider decides how its shape compares to a circle.

**Example:**

```cpp
// Dispatch regardless of the other collider's concrete type.
bool hit = ballCircle->overlaps(*someOtherCollider);
```

### 4.5 `bool overlapsCircle(const CircleCollider& other) const`

**Circle-vs-circle** test. Compares the squared distance between centers against
the square of the summed radii. Comparing squared distances avoids a `sqrt`
(cheaper, no precision loss). Returns `false` if either circle lacks a Transform.

**Example:**

```cpp
aurora::CircleCollider a(entityA, 10.0f);
aurora::CircleCollider b(entityB, 15.0f);

if (a.overlapsCircle(b)) {
    // The two circles intersect.
}
```

### 4.6 `bool overlapsBox(const BoxCollider& other) const`

**Circle-vs-box** test that **delegates** to `other.overlapsCircle(*this)`. The
math is intentionally not reimplemented here; swapping the operand order reuses
the single source of truth in `BoxCollider`.

**Example:**

```cpp
aurora::CircleCollider ball(entityBall, 12.0f);
aurora::BoxCollider wall(entityWall, 200.0f, 16.0f);

if (ball.overlapsBox(wall)) {
    // The ball touches the wall (delegated to BoxCollider::overlapsCircle).
}
```

## 5. Notes and edge cases

- **No own position.** The center always comes from the `Transform` via
  `getX`/`getY`; never cache it in the collider.
- **Single source for box-vs-circle.** Do not reimplement the geometry here; it
  delegates to `BoxCollider` to keep results consistent by construction.
- **Radius only.** It is a true circle; there is no ellipse or non-uniform scale
  handling yet. `Transform::getScale()` does not affect the collision radius.
- **Null-safe.** Overlap methods return `false` when a required `transform_` is
  missing; `getX`/`getY` fall back to `0.0f` so callers' math remains defined.