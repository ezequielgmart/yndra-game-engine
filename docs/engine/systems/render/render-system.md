# RenderSystem

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [RenderSystem() / ~RenderSystem()](#41-rendersystem--rendersystem)
   - [void draw(Scene& scene, IRenderer& renderer)](#42-void-drawscene-scene-irenderer-renderer)
   - [void drawColliders(Scene& scene, IRenderer& renderer)](#43-void-drawcollidersscene-scene-irenderer-renderer)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`RenderSystem` is a **stateless system that draws every renderable entity of a
`Scene`**. It traverses the scene, and for each `GameObject` that has **both** a
`Transform` and a `SpriteRender`, it draws the sprite at the `Transform`
position. It also offers a debug pass that outlines colliders.

It lives in `aurora/sdk/systems/render/render.h` / `.cpp` and is declared inside
the `aurora` namespace.

## 2. Purpose

`RenderSystem` bridges components to the backend renderer:

- **Traverse + draw.** It iterates the scene via `Scene::forEachObject` and draws
  each renderable object.
- **Component-driven, not entity-driven.** It never references `Player`, `Ball`,
  or `Brick`; any object with `Transform` + `SpriteRender` is drawn.
- **No ownership.** It does **not** own the renderer or the scene; both are
  passed into each call, so the system holds no state and can be reused across
  frames or backends.
- **Centered convention.** The sprite is drawn **centered** on the `Transform`,
  matching the `BoxCollider` convention (`Transform.position` = center of the
  entity).
- **Debug visualization.** `drawColliders` outlines collider shapes (red by
  default), matching the legacy debug behavior.

## 3. How to use it

Call `draw(scene, renderer)` **once per frame**, between the backend's
`beginFrame()`/`endFrame()`. Optionally call `drawColliders(scene, renderer)`
afterwards when debug mode is on.

### Example: drawing a frame

```cpp
#include "systems/render/render.h"
#include "systems/render/IRenderer.h"
#include "scene/scene.h"

aurora::RenderSystem renderSystem;

void renderFrame(aurora::Scene& scene, aurora::IRenderer& renderer, bool debug) {
    renderer.beginFrame();
    renderer.clear(aurora::Color{20, 20, 30, 255});

    renderSystem.draw(scene, renderer);            // draw sprites

    if (debug) {
        renderSystem.drawColliders(scene, renderer); // outline colliders on top
    }

    renderer.endFrame();
}
```

## 4. API Reference

### 4.1 `RenderSystem()` / `~RenderSystem()`

Default constructor and destructor. The system is **stateless** (no members), so
you can create one instance and reuse it every frame, or create a temporary one —
both behave identically.

**Example:**

```cpp
// A single reusable instance.
aurora::RenderSystem renderSystem;
```

### 4.2 `void draw(Scene& scene, IRenderer& renderer)`

Draws every renderable object in `scene` using `renderer`. An object is
renderable **iff** it has both a `SpriteRender` and a `Transform`. For each one it:

1. Reads the sprite's full `width`/`height`.
2. Converts the center `Transform` position to the top-left draw position
   (`drawX = x - width/2`, `drawY = y - height/2`).
3. Loads the texture by path (`loadTexture` is cached, so this is cheap) and
   skips drawing if the handle is `0`.
4. Draws the full sprite (empty `src` region) at the computed destination.

Call it once per frame, between `beginFrame`/`endFrame`.

**Example:**

```cpp
// Inside renderer.beginFrame() ... renderer.endFrame():
renderSystem.draw(scene, renderer);
```

### 4.3 `void drawColliders(Scene& scene, IRenderer& renderer)`

Draws the collider shapes on top of sprites (**debug only**), red by default. For
each object with a `Transform`, it tries a `CircleCollider` first, then a
`BoxCollider` (an object has at most one collider):

- **Circle** → `drawColliderCircle(x, y, radius)`.
- **Box** → converts the full width/height to signed half-extent offsets and
  calls `drawColliderRect(x, y, -halfW, -halfH, +halfW, +halfH)`.

Call it **after** `draw()` so outlines appear over sprites.

**Example:**

```cpp
renderSystem.draw(scene, renderer);
if (aurora::World::instance().getDebugModeOn()) {
    renderSystem.drawColliders(scene, renderer);
}
```

## 5. Notes and edge cases

- **Draw-order contract.** Always call `draw()` between the backend's
  `beginFrame()` and `endFrame()`. `drawColliders()` goes after `draw()` if you
  want outlines visible on top.
- **Renderable = `Transform` + `SpriteRender`.** An object missing either is
  silently skipped. A `SpriteRender` with width/height `0` or an empty path will
  not produce a visible sprite.
- **Centered drawing.** The system converts center → top-left for you. Do not
  pre-offset positions in gameplay code.
- **Texture caching.** `loadTexture` is cached by path in the backend, so calling
  it every frame per object does not re-decode images; a `0` handle means load
  failure and the object is skipped that frame.
- **Rotation not applied by `draw()`.** This pass draws sprites unrotated
  (`rotation = 0`). `Transform` rotation/scale are not consumed here yet; add a
  dedicated path if a game needs rotated sprites.
- **One collider per object (debug pass).** `drawColliders` checks circle then
  box; if no collider is present the object is skipped.