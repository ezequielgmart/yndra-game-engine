# BasicPhysicsSystem

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [BasicPhysicsSystem() / ~BasicPhysicsSystem()](#41-basicphysicssystem--basicphysicssystem)
   - [void step(Scene& scene)](#42-void-stepscene-scene)
5. [How it works (internal pipeline)](#5-how-it-works-internal-pipeline)
   - [Contact detection helpers](#51-contact-detection-helpers)
   - [void reflect(float& vx, float& vy, float nx, float ny)](#52-void-reflectfloat-vx-float-vy-float-nx-float-ny)
6. [Notes and edge cases](#6-notes-and-edge-cases)

---

## 1. What it is

`BasicPhysicsSystem` is the physics **"detect + resolve" system**. It runs one
fixed step over a `Scene`: it collects every collidable entity, tests every pair
for overlap, notifies the involved components, and reflects/pushes dynamic bodies
apart.

It lives in `aurora/sdk/systems/physics/basic_physics.h` / `.cpp` and is declared
inside the `aurora` namespace.

## 2. Purpose

`BasicPhysicsSystem` performs, and only performs, the collision phase of a fixed
step, **after** every `Body2D` has already integrated its velocity into its
`Transform` (`Body2D::onFixedUpdate`). Specifically, for each overlapping pair it:

1. Fires `onCollisionEnter()` on **both** colliders (`A` first, then `B`).
2. Computes the collision **normal** and **penetration** depth.
3. **Reflects** the velocity of the **dynamic** body (one that has a `Body2D`);
   a collider with **no** `Body2D` is treated as **static** (walls, the paddle).
4. **Pushes** the `Transform` out of penetration (positional correction).

Design rules that make it decoupled and predictable:

- **It knows components, not entities.** It never mentions `Ball`, `Paddle`, or
  `Brick`; anything with a `Collider` + `Transform` participates.
- **It holds no per-frame cache.** Each step it rebuilds a small temporary list
  from the `Scene` in a single `forEachObject` pass.
- **It moves objects only through their `Transform`**, the single source of truth
  for position.
- **Deterministic.** Callers must invoke `step()` exactly once per fixed step,
  after integration, so physics is identical regardless of framerate.
- **Gameplay wins velocity.** If a component replaces its velocity inside
  `onCollisionEnter`, the system detects the change and **skips** that side's
  reflection (the callback decides the outcome). Positional push-out is still
  always applied so bodies never remain overlapped.

## 3. How to use it

Create one `BasicPhysicsSystem` (it is stateless, so lifetime is up to you) and
call `step(scene)` once per **fixed** timestep, after all `Body2D` integration has
run for that step.

### Example: running physics once per fixed step

```cpp
#include "systems/physics/basic_physics.h"
#include "scene/scene.h"

aurora::BasicPhysicsSystem physics;

// Inside your fixed-step loop, AFTER the scene's fixedUpdate (which runs
// Body2D::onFixedUpdate for every body):
void onFixedStep(aurora::Scene& scene, float /*fixedDt*/) {
    scene.fixedUpdate(1.0f / 60.0f); // 1) integrate all Body2D velocities
    physics.step(scene);             // 2) detect + resolve collisions
}
```

## 4. API Reference

### 4.1 `BasicPhysicsSystem()` / `~BasicPhysicsSystem()`

Default constructor and destructor. The system is **stateless** (no members), so
you can create it once and reuse it every step, or create a temporary one per
step — both behave identically.

**Example:**

```cpp
// One instance reused across the whole game loop.
aurora::BasicPhysicsSystem physics;
```

### 4.2 `void step(Scene& scene)`

Detects and resolves **one fixed step** over the given `scene`. This is the only
public entry point. Call it **exactly once per fixed step**, after integration.
It rebuilds its collidable list from the scene every call (no persistent cache)
and never modifies anything except the involved bodies' velocities and
`Transform` positions.

**Example:**

```cpp
// Minimal fixed-step driver:
void fixedLoopTick(aurora::Scene& scene, float fixedDt) {
    scene.fixedUpdate(fixedDt);   // Body2D writes new positions from velocity
    physics.step(scene);          // handle contacts, reflect + push out
}
```

## 5. How it works (internal pipeline)

The helpers below live in an **anonymous namespace** inside `basic_physics.cpp`,
so they are **internal** and not callable by game code. They are documented here
to explain the behavior of `step()` and what a developer can expect from it.

### 5.1 Contact detection helpers

Each helper takes two entities' `Transform`/collider data and fills a `Contact`
struct (`nx`, `ny` = unit normal pointing from `A` to `B`; `penetration` = overlap
depth along the normal, `>= 0`). It returns `true` when the two shapes actually
overlap.

- **`boxVsBox` (AABB vs AABB).** Computes per-axis overlap from the sum of
  half-extents minus the center distance. If both axes overlap, the **minimum
  penetration axis** becomes the contact normal. (Y-down convention: "top" is the
  smaller Y.)
- **`circleVsCircle`.** Compares squared distance against the summed radii. If
  overlapping, the normal is the normalized center-to-center vector and
  penetration is `radiusSum - dist`. When centers coincide (dist ≈ 0) it picks an
  arbitrary axis to avoid a divide-by-zero.
- **`boxVsCircle` (box = A, circle = B).** Clamps the circle center to the box to
  find the closest point, then compares squared distance to the radius. If the
  circle center is inside the box, penetration is derived from the shallowest
  axis so the circle is pushed out the nearest side.
- **`computeContact(A, B, out)`.** Dispatches by concrete collider type via
  `dynamic_cast` (box/box, circle/circle, box/circle, circle/box). This is why
  `findComponent<T>()` is used to collect colliders: a subclass like
  `PaddleCollider : BoxCollider` still participates.

**What this means for you (behavioral contract):**

```text
- Two static shapes (no Body2D on either) are skipped: nothing to resolve.
- The cheap pre-test uses Collider::overlaps(); only true overlaps run computeContact.
- The normal points from A to B; whoever is dynamic is reflected/pushed.
```

### 5.2 `void reflect(float& vx, float& vy, float nx, float ny)`

Reflects a velocity across the contact normal:

```text
v' = v - 2 * (v · n) * n
```

It factors the component of velocity along the normal and flips it, so the body
bounces away from the surface. Static bodies are never reflected (no `Body2D` to
write to), and kinematic bodies are skipped by the integration/reflection guards.

**Example (behavioral):**

```text
// A ball moving right (+x) hits a vertical wall; normal = (-1, 0).
//   v = (100, 0), n = (-1, 0)
//   v·n = -100
//   v' = (100, 0) - 2*(-100)*(-1, 0) = (-100, 0)  -> bounces left
```

## 6. Notes and edge cases

- **Order matters.** Always call `step()` **after** integration (`fixedUpdate`),
  and **once per fixed step**. Calling it in `onUpdate` or multiple times per
  step breaks determinism and can cause jitter.
- **Gameplay-authoritative velocity.** If a component changes its velocity inside
  `onCollisionEnter`, `step()` detects this (comparing pre/post velocity with a
  small epsilon) and **skips** that side's reflection. The callback "wins". The
  positional push-out is still applied so bodies never stay stuck overlapping.
- **Static vs. dynamic vs. kinematic.** A collider with no `Body2D` is static and
  never moves. A dynamic body (`Body2D`, not kinematic) is reflected and pushed
  out. A **kinematic** body (e.g. the ball glued to the paddle) is moved by
  gameplay code, so `step()` does not integrate or reflect it, keeping a single
  writer per state.
- **Display-only side effects.** Components may react in `onCollisionEnter`
  (e.g. start a brick's death timer) but must **not** move positions — that is
  physics' job. `step()` is the only place that repositions bodies from a contact.
- **Complexity is O(n²) pairs.** Fine for the current small scenes; a broad-phase
  (grid/quadtree) can be added later without changing this public API.
- **Debug output.** When `World::instance().getDebugModeOn()` is true, `step()`
  prints diagnostic counts; this is temporary instrumentation and does not affect
  behavior.
- **No restitution/friction/mass yet.** Collisions are perfectly elastic
  (reflection) plus positional correction. Material properties can be layered on
  later.