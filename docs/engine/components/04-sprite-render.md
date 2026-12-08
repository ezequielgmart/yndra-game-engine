# SpriteRender

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [SpriteRender(GameObject* owner)](#41-spriterendergameobject-owner)
   - [void setSpritePath(std::string value)](#42-void-setspritepathstdstring-value)
   - [void setWidth(float value)](#43-void-setwidthfloat-value)
   - [void setHeight(float value)](#44-void-setheightfloat-value)
   - [std::string getSpritePath() const](#45-stdstring-getspritepath-const)
   - [float getWidth() const / float getHeight() const](#46-float-getwidth-const--float-getheight-const)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`SpriteRender` is the component that stores **which sprite to draw** (an asset
path) and its **draw size** (full width and height). It is a plain data
component: it holds no position and performs no drawing itself.

It lives in `aurora/sdk/components/render/sprite_render.h`, derives from
`Component`, and is declared inside the `aurora` namespace.

## 2. Purpose

`SpriteRender` decouples *what* to draw from *how* to draw it:

- It stores `sprite_path`, `width`, and `height`.
- The **render system** reads these values together with the owner's `Transform`
  to draw the sprite.
- It mirrors the `BoxCollider` convention so visuals and collision line up:
  the sprite is drawn **centered** on the `Transform`, and `width`/`height` are
  the **full** size (not half-extents).

The renderer converts center → top-left when building the destination rectangle:

```text
drawX = transform.x - width  * 0.5f;
drawY = transform.y - height * 0.5f;
```

## 3. How to use it

Attach a `SpriteRender`, set the asset path and draw size, and give the entity a
`Transform` position. The render system does the actual drawing each frame.

### Example: attaching a sprite to an entity

```cpp
#include "components/render/sprite_render.h"
#include "components/transform/transform.h"

aurora::GameObject* paddle = scene->createGameObject("Paddle");

auto* sprite = paddle->addComponent<aurora::SpriteRender>();
sprite->setSpritePath("assets/paddle.png");
sprite->setWidth(120.0f);   // full width
sprite->setHeight(24.0f);   // full height

// The paddle is drawn centered on its Transform position.
paddle->getComponent<aurora::Transform>()->setPosition(400.0f, 550.0f);
```

## 4. API Reference

### 4.1 `SpriteRender(GameObject* owner)`

Constructs the component bound to its owner. `width` and `height` default to
`0.0f` and the sprite path is empty, so remember to configure it after creation.

**Example:**

```cpp
// Usually added via addComponent<SpriteRender>(). Conceptually:
aurora::SpriteRender* s = new aurora::SpriteRender(ownerGameObject); // owner is a GameObject*
```

### 4.2 `void setSpritePath(std::string value)`

Sets the asset path of the image to draw (typically relative to the asset root /
working directory). The value is copied into the component.

**Example:**

```cpp
sprite->setSpritePath("assets/ball.png");
```

### 4.3 `void setWidth(float value)`

Sets the **full** draw width (not a half-extent). The renderer uses it to build
the destination rectangle.

**Example:**

```cpp
sprite->setWidth(64.0f); // the sprite will be drawn 64 units wide
```

### 4.4 `void setHeight(float value)`

Sets the **full** draw height (not a half-extent).

**Example:**

```cpp
sprite->setHeight(64.0f); // the sprite will be drawn 64 units tall
```

### 4.5 `std::string getSpritePath() const`

Returns the currently configured asset path. Useful to check whether a sprite
has been assigned, or to reuse it when cloning/spawning entities.

**Example:**

```cpp
if (sprite->getSpritePath().empty()) {
    // No sprite configured yet; fall back to a default or skip drawing.
}
```

### 4.6 `float getWidth() const` / `float getHeight() const`

Read the configured full draw size. Commonly used to keep a `BoxCollider`
synchronized with the visual size.

**Example:**

```cpp
// Keep a BoxCollider sized to match the sprite (both use full extents).
auto* box = entity->addComponent<aurora::BoxCollider>(
    sprite->getWidth(), sprite->getHeight());
```

## 5. Notes and edge cases

- **Centered draw.** The sprite is drawn centered on the `Transform` position.
  Do not subtract half the size yourself when setting the position.
- **Full extents, not half-extents.** `width`/`height` are the *total* size.
  This matches `BoxCollider`, so a sprite and its collider line up 1:1.
- **No position stored.** Like every engine component here, it reads position
  from the `Transform` (single source of truth).
- **No drawing here.** Rendering is performed by the render system, not by this
  component. Changing path/size at runtime is safe; the renderer reads the new
  values on the next draw call.
- **Defaults are zero.** A freshly added `SpriteRender` has `width = height = 0`
  and an empty path, so a sprite will not render visibly until configured.