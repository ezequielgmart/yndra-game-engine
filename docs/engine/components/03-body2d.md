# Body2D

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [Body2D(GameObject* owner)](#41-body2dgameobject-owner)
   - [void setVelocity(float veloX, float veloY)](#42-void-setvelocityfloat-velox-float-veloy)
   - [void setVelocityX(float veloX)](#43-void-setvelocityxfloat-velox)
   - [void setVelocityY(float veloY)](#44-void-setvelocityyfloat-veloy)
   - [float getVelocityX() const / float getVelocityY() const](#45-float-getvelocityx-const--float-getvelocityy-const)
   - [void setIsKinematic(bool value) / bool isKinematic() const](#46-void-setiskinematicbool-value--bool-iskinematic-const)
   - [void onFixedUpdate(float fixedDt)](#47-void-onfixedupdatefloat-fixeddt)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`Body2D` is a simple 2D physics body, analogous to Unity's `Rigidbody2D`. It
stores a **velocity** (`velocityX`, `velocityY`) and a **kinematic flag**, and on
every fixed timestep it integrates that velocity **into the owner's `Transform`**.

It lives in `aurora/sdk/components/body2d/body2d.h`, derives from `Component`,
and is declared inside the `aurora` namespace.

## 2. Purpose

`Body2D` provides framerate-independent motion **without ever duplicating the
position**:

- It **does not store position.** The `Transform` remains the single source of
  truth for where the entity is.
- It stores only `velocityX`, `velocityY` and `is_kinematic`.
- On each fixed step it computes `newPos = oldPos + velocity * fixedDt` and
  writes the result **into the `Transform`**.

That is what "`Body2D` controls the `Transform`" means: it *writes* position
through the `Transform` each fixed tick, but it never holds a second copy of
`x/y`.

The **kinematic flag** separates two kinds of bodies:

- **Kinematic** (`true`): moved by *gameplay code* (e.g. a paddle following
  input, or a ball glued to the paddle). The physics step must not integrate it,
  or the `Transform` would have **two writers**.
- **Dynamic** (`false`): moved by the *physics step* through velocity
  integration (e.g. a free-flying ball).

## 3. How to use it

Attach a `Body2D` to an entity that should move by velocity, set the velocity,
and let the fixed loop integrate it. Mark it kinematic when the motion comes from
your own code instead of from velocity integration.

### Example: a dynamic ball with a starting velocity

```cpp
#include "components/body2d/body2d.h"
#include "components/transform/transform.h"

// In your Scene setup:
aurora::GameObject* ball = scene->createGameObject("Ball");

auto* body = ball->addComponent<aurora::Body2D>();
body->setVelocity(120.0f, 240.0f);   // diagonal motion in units/second

// Position it (the Transform is the source of truth).
ball->getComponent<aurora::Transform>()->setPosition(400.0f, 300.0f);

// From here on, the fixed loop calls Body2D::onFixedUpdate(fixedDt) every fixed
// step, which advances the ball's Transform by velocity * fixedDt automatically.
```

## 4. API Reference

### 4.1 `Body2D(GameObject* owner)`

Constructs the body bound to its owner. Velocity defaults to `(0, 0)` and
`is_kinematic` defaults to `false` (dynamic). The owner is injected by
`GameObject::addComponent`, never passed by hand.

**Example:**

```cpp
// Usually added through addComponent<Body2D>(). Conceptually:
aurora::Body2D* body = new aurora::Body2D(ownerGameObject); // owner is a GameObject*
```

### 4.2 `void setVelocity(float veloX, float veloY)`

Sets both velocity components at once, in **units per second**. Use this when you
know the full velocity (e.g. on launch).

**Example:**

```cpp
// Launch up and to the right.
body->setVelocity(300.0f, -300.0f);
```

### 4.3 `void setVelocityX(float veloX)`

Sets only the horizontal velocity, leaving the vertical component untouched.

**Example:**

```cpp
// Bounce horizontally off a wall: invert only X.
body->setVelocityX(-body->getVelocityX());
```

### 4.4 `void setVelocityY(float veloY)`

Sets only the vertical velocity, leaving the horizontal component untouched.

**Example:**

```cpp
// Apply an upward bounce (negative Y is up in the Y-down convention).
body->setVelocityY(-bounceSpeed);
```

### 4.5 `float getVelocityX() const` / `float getVelocityY() const`

Read the current velocity components. Handy for reflections, speed checks, or
deciding on state transitions.

**Example:**

```cpp
const float vx = body->getVelocityX();
const float vy = body->getVelocityY();
const float speedSq = vx * vx + vy * vy; // compare against a threshold if needed
```

### 4.6 `void setIsKinematic(bool value)` / `bool isKinematic() const`

Marks the body as kinematic (`true`) or dynamic (`false`) and reads that flag.
Kinematic bodies are positioned by gameplay code; dynamic bodies are integrated
by `Body2D::onFixedUpdate`.

**Example:**

```cpp
// A ball "glued" to the paddle: gameplay code moves it, so mark it kinematic.
body->setIsKinematic(true);
// ...ball follows the paddle here...
// Release/launch it: it now moves by its own velocity again.
body->setIsKinematic(false);

// Query the current mode if needed.
if (body->isKinematic()) {
    // gameplay code is responsible for the Transform
}
```

### 4.7 `void onFixedUpdate(float fixedDt)`

Called **once per fixed timestep** by the fixed loop (not by `onUpdate`). If the
body is kinematic it **returns early**. Otherwise it:

1. Resolves the owner's `Transform` (guarding against a missing owner or
   `Transform`).
2. Integrates `nextX = x + velocityX * fixedDt`, `nextY = y + velocityY * fixedDt`.
3. Writes the result **into the `Transform`** via `setPosition`.

Because `fixedDt` is always the same value, physics runs identically on every
machine regardless of framerate.

**Example:**

```cpp
// The fixed loop calls this for you. Conceptually, advancing one 60 Hz step:
body->onFixedUpdate(1.0f / 60.0f);
```

## 5. Notes and edge cases

- **Single writer per state (integrity rule).** Kinematic → your code writes the
  `Transform`. Dynamic → `Body2D` writes it. `onFixedUpdate` enforces this by
  returning early when kinematic, preventing drift/vibration when two writers
  would otherwise fight over `x/y`.
- **Always use fixed steps.** Integration happens in `onFixedUpdate`, never in
  `onUpdate`, so results are deterministic and framerate-independent.
- **No forces, mass, or drag yet.** `Body2D` is intentionally minimal: velocity
  integration only. Add forces later if a game needs them.
- **Requires a `Transform`.** Scene-created entities always have one; the method
  still guards against a missing `Transform`/owner and no-ops safely.
- **Velocity is not normalized.** Very large velocities can "tunnel" through thin
  colliders; if that becomes an issue, clamp speed or use swept collision later.