# Transform

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [Transform(GameObject* owner)](#41-transformgameobject-owner)
   - [void setPosition(float x, float y)](#42-void-setpositionfloat-x-float-y)
   - [void setX(float x)](#43-void-setxfloat-x)
   - [void setY(float y)](#44-void-setyfloat-y)
   - [void setRotation(float rotation)](#45-void-setrotationfloat-rotation)
   - [void setScale(float scale)](#46-void-setscalefloat-scale)
   - [float getX() const / float getY() const](#47-float-getx-const--float-gety-const)
   - [float getRotation() const](#48-float-getrotation-const)
   - [float getScale() const](#49-float-getscale-const)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`Transform` is the component that stores a `GameObject`'s **position** (`x`,
`y`), **rotation** (degrees) and **uniform scale**. It derives from `Component`
and is attached automatically to every entity created through
`Scene::createGameObject`.

It lives in `aurora/sdk/components/transform/transform.h` and is declared inside
the `aurora` namespace.

## 2. Purpose

`Transform` is the **single source of truth for an entity's position** in the
engine. No other component keeps its own copy of `x/y`; instead they read and
write the `Transform`:

- `Body2D` integrates velocity **into** the `Transform` each fixed step.
- `Collider` reads its world-space center from the `Transform`
  (`Collider::transform_` caches a pointer to it).
- `SpriteRender` plus the render system draw the sprite **centered** on the
  `Transform` position.
- `CustomBehaviour` (gameplay code) reads/writes movement through the
  `transform()` helper.

Because there is exactly one place holding the position, entities never
"desync" from their visuals, colliders, or physics.

## 3. How to use it

You normally **do not create** a `Transform` yourself: `Scene::createGameObject`
adds one first so every entity has it by contract. Inside a component, retrieve
it with `owner->getComponent<Transform>()`, or use the `transform()` helper
provided by `CustomBehaviour`.

### Example: reading and writing the Transform from gameplay code

```cpp
#include "components/behaviour/custom_behaviour.h"
#include "components/transform/transform.h"

class MoveRight : public aurora::CustomBehaviour {
public:
    using CustomBehaviour::CustomBehaviour;

    void onUpdate(float dt) override {
        aurora::Transform* t = transform();      // shortcut from CustomBehaviour
        if (t != nullptr) {
            // Move 100 world units per second to the right.
            // Multiplying by dt keeps the motion framerate-independent.
            t->setX(t->getX() + 100.0f * dt);
        }
    }
};
```

## 4. API Reference

### 4.1 `Transform(GameObject* owner)`

Builds the component and binds it to its owner. The constructor is `explicit`,
so a `GameObject*` is never silently converted into a `Transform`. All fields
have in-class defaults: `x = 0`, `y = 0`, `rotation = 0`, `scale = 1`.

**Example:**

```cpp
// Usually created for you by Scene::createGameObject. Conceptually:
aurora::Transform* t = new aurora::Transform(ownerGameObject); // owner is a GameObject*
```

### 4.2 `void setPosition(float x, float y)`

Sets both coordinates at once. Preferred over two separate calls when you
already have the final position (for example after physics integration or a
teleport/respawn).

**Example:**

```cpp
// Place the entity at screen center (or a spawn point).
t->setPosition(320.0f, 240.0f);
```

### 4.3 `void setX(float x)`

Sets only the horizontal coordinate, leaving `y` untouched. Best for purely
horizontal movement such as a paddle.

**Example:**

```cpp
// Read the current X, add horizontal motion, write it back.
t->setX(t->getX() + paddleSpeed * dt);
```

### 4.4 `void setY(float y)`

Sets only the vertical coordinate, leaving `x` untouched. Remember the Y-down
convention: increasing `Y` moves the entity **down** the screen.

**Example:**

```cpp
// Let an entity fall: increase Y over time.
t->setY(t->getY() + fallSpeed * dt);
```

### 4.5 `void setRotation(float rotation)`

Sets the rotation in degrees. It is a plain float value: no wrapping (0–360) is
applied by `Transform`; interpretation (how rotation is applied to drawing) is
the render system's responsibility.

**Example:**

```cpp
// Spin 180 degrees per second.
t->setRotation(t->getRotation() + 180.0f * dt);
```

### 4.6 `void setScale(float scale)`

Sets a **uniform** scale factor (default `1.0`). There is no separate X/Y scale;
the same factor applies to both axes.

**Example:**

```cpp
// Make the entity twice as large.
t->setScale(2.0f);
```

### 4.7 `float getX() const` / `float getY() const`

Read the current horizontal / vertical coordinate. Heavily used by `Body2D`,
colliders, and rendering, so they are inline (`const`) accessors with no overhead.

**Example:**

```cpp
float centerX = t->getX();
float centerY = t->getY();
// e.g. use to compute a distance or clamp movement to screen bounds.
```

### 4.8 `float getRotation() const`

Reads the current rotation in degrees.

**Example:**

```cpp
float currentDegrees = t->getRotation();
```

### 4.9 `float getScale() const`

Reads the current uniform scale.

**Example:**

```cpp
float currentScale = t->getScale();
if (currentScale > 1.0f) {
    // the entity has been enlarged
}
```

## 5. Notes and edge cases

- **Coordinate convention.** The engine follows SDL-like coordinates:
  **Y grows downward**, so a smaller `y` is "higher" on screen. Keep this in
  mind when writing movement logic.
- **Do not duplicate position.** No other component should keep its own `x/y`;
  always read and write through `Transform` (that is what keeps physics,
  colliders, and rendering in sync).
- **The Scene provides the Transform.** `Scene::createGameObject` always attaches
  a `Transform` first. Only manually built objects need
  `addComponent<Transform>()`; do not add a second one to a Scene-created
  entity.
- **Values only; the renderer interprets them.** `Transform` just stores
  position/rotation/scale. How rotation and scale translate into pixels (pivots,
  matrices) is decided by the render system.
- **No parent/child.** There is no hierarchy yet; positions are world-space
  coordinates.