# IRenderer (Abstract Rendering Interface)

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [Support Types](#4-support-types)
   - [struct Color](#41-struct-color)
   - [struct Rect](#42-struct-rect)
   - [using TextureHandle](#43-using-texturehandle)
5. [API Reference](#5-api-reference)
   - [virtual bool init(const char* title, int width, int height) = 0](#51-virtual-bool-initconst-char-title-int-width-int-height--0)
   - [virtual void shutdown() = 0](#52-virtual-void-shutdown--0)
   - [virtual TextureHandle loadTexture(const std::string& path) = 0](#53-virtual-texturehandle-loadtextureconst-stdstring-path--0)
   - [virtual void beginFrame() = 0](#54-virtual-void-beginframe--0)
   - [virtual void clear(Color c) = 0](#55-virtual-void-clearcolor-c--0)
   - [virtual void drawSprite(...) = 0](#56-virtual-void-drawsprite-texturehandle-tex-rect-src-rect-dst-float-rotation--0f-color-tint--255255255255--0)
   - [virtual void drawColliderRect(...) = 0](#57-virtual-void-drawcolliderrect-float-x-float-y-float-left-float-top-float-right-float-bottom-color-tint--2550255--0)
   - [virtual void drawColliderCircle(...) = 0](#58-virtual-void-drawcollidercircle-float-cx-float-cy-float-radius-color-tint--2550255--0)
   - [virtual void endFrame() = 0](#59-virtual-void-endframe--0)
   - [virtual bool pumpEvents(IInput& input) = 0](#510-virtual-bool-pumpeventsiinput-input--0)
6. [Notes and edge cases](#6-notes-and-edge-cases)

---

## 1. What it is

`IRenderer` is the **abstract rendering interface** the engine depends on. It
defines everything a backend must provide to draw the game: initialization,
texture loading, a per-frame draw lifecycle, sprite and collider debug drawing,
and a non-blocking event pump. Concrete backends (SDL, OpenGL, etc.) implement
it so the rest of the engine never depends on a specific graphics API.

It lives in `aurora/sdk/systems/render/IRenderer.h` and is declared inside the
`aurora` namespace.

## 2. Purpose

`IRenderer` decouples what the engine wants to draw from how it is drawn:

- **Backend-agnostic.** The engine talks to `IRenderer`; `SDLRenderer` (or any
  future backend) does the actual GPU/window work.
- **Owns the frame lifecycle.** `beginFrame` → `clear` → draw calls →
  `endFrame` gives every backend a consistent place to set up and flush a frame.
- **Portable texture handles.** Textures are referenced by an engine-owned
  `TextureHandle` (`uint32_t`), never an `SDL_Texture`, so handles do not leak
  backend types into the engine.
- **The single event pump.** `pumpEvents` is the one place that reads input
  events each frame and feeds them into an `IInput`, keeping event handling
  centralized.
- **Debug geometry.** `drawColliderRect` / `drawColliderCircle` let a debug
  system visualize collisions through the same backend.

## 3. How to use it

You do not implement `IRenderer` unless you are writing a backend. Game code and
systems (like `RenderSystem`) receive an `IRenderer&` and call its methods. The
typted flow per frame:

- Call `init(...)` once at startup, `shutdown()` at exit.
- Each frame: `pumpEvents()` → `beginFrame()` → `clear()` → draw calls →
  `endFrame()`.

### Example: driving the renderer for one frame (engine-side)

```cpp
#include "systems/render/IRenderer.h"

// Startup
if (!renderer.init("My Game", 800, 600)) {
    // handle failure
}

// Per frame (order matters)
bool running = renderer.pumpEvents(input);   // pump input first
if (running) {
    renderer.beginFrame();
    renderer.clear(aurora::Color{30, 30, 40, 255});
    // ... draw sprites / colliders ...
    renderer.endFrame();
}

// Shutdown
renderer.shutdown();
```

## 4. Support Types

### 4.1 `struct Color`

RGBA color with 8-bit channels (0–255 each).

```cpp
aurora::Color red{255, 0, 0, 255};
```

### 4.2 `struct Rect`

Axis-aligned rectangle with `x, y, w, h`. As `src` it describes a region of a
texture atlas; as `dst` it describes a position and size (in pixels) on screen.

```cpp
aurora::Rect dst{100.0f, 50.0f, 64.0f, 32.0f}; // x, y, width, height
```

### 4.3 `using TextureHandle`

An engine-owned `uint32_t` identifier for a texture. Deliberately **not** an
`SDL_Texture`; the concrete renderer maps it to a real backend resource.

```cpp
aurora::TextureHandle tex = renderer.loadTexture("assets/ball.png"); // 0 = failure
```

## 5. API Reference

### 5.1 `virtual bool init(const char* title, int width, int height) = 0`

Initializes the backend (window, device, etc.). Returns `true` on success,
`false` on failure.

**Example:**

```cpp
if (!renderer.init("My Game", 800, 600)) {
    // abort or show an error
}
```

### 5.2 `virtual void shutdown() = 0`

Releases everything acquired by `init` (window, textures, device). Call once at
exit.

**Example:**

```cpp
renderer.shutdown();
```

### 5.3 `virtual TextureHandle loadTexture(const std::string& path) = 0`

Loads an image from disk and returns a `TextureHandle`, or `0` on failure. The
SDL backend caches by path, so calling it every frame for the same path does not
re-decode the image.

**Example:**

```cpp
const aurora::TextureHandle tex = renderer.loadTexture("assets/brick.png");
if (tex == 0) {
    // texture failed to load; skip drawing
}
```

### 5.4 `virtual void beginFrame() = 0`

Called **once at the start of a frame**. Sets up any per-frame backend state
(e.g. clearing the back buffer, preparing the target).

**Example:**

```cpp
renderer.beginFrame();
```

### 5.5 `virtual void clear(Color c) = 0`

Fills the whole back buffer with a single color.

**Example:**

```cpp
renderer.clear(aurora::Color{0, 0, 0, 255}); // black background
```

### 5.6 `virtual void drawSprite(TextureHandle tex, Rect src, Rect dst, float rotation = 0.f, Color tint = {255,255,255,255}) = 0`

Draws a sprite from a texture atlas.

- `src` — the region of the atlas to sample.
- `dst` — position+size on screen.
- `rotation` — in **RADIANS** around the sprite's origin (default `0`).
- `tint` — per-draw color modulation (default opaque white = no tint).

**Example:**

```cpp
// Draw the whole texture (src 0,0,0,0 = full) at a position and size.
const aurora::Rect src{0.0f, 0.0f, 0.0f, 0.0f};
const aurora::Rect dst{100.0f, 120.0f, 64.0f, 64.0f};
renderer.drawSprite(tex, src, dst); // opaque, unrotated
```

### 5.7 `virtual void drawColliderRect(float x, float y, float left, float top, float right, float bottom, Color tint = {255,0,0,255}) = 0`

Draws a (debug) outline rectangle for a box collider. `x, y` is the **center**;
`left`, `top`, `right`, `bottom` are **signed offsets relative to that center**
(e.g. `left = -halfW`, `right = +halfW`). Red by default.

**Example:**

```cpp
// halfW/halfH derived from a BoxCollider's full width/height.
renderer.drawColliderRect(centerX, centerY, -halfW, -halfH, halfW, halfH);
```

### 5.8 `virtual void drawColliderCircle(float cx, float cy, float radius, Color tint = {255,0,0,255}) = 0`

Draws a (debug) outline circle for a circle collider. Red by default.

**Example:**

```cpp
renderer.drawColliderCircle(ballX, ballY, ballRadius);
```

### 5.9 `virtual void endFrame() = 0`

Called **once at the end of a frame**. Flushes/presents the back buffer.

**Example:**

```cpp
renderer.endFrame();
```

### 5.10 `virtual bool pumpEvents(IInput& input) = 0`

**Non-blocking** event pump that runs **once per frame**. Reads pending backend
events, forwards key events into `input` (via `IInput::handleSDLEvent`), and
returns `false` when the user wants to quit, `true` otherwise.

**Example:**

```cpp
if (!renderer.pumpEvents(input)) {
    // user closed the window / requested quit
    running = false;
}
```

## 6. Notes and edge cases

- **Frame order is a contract.** Always call, in order: `pumpEvents` →
  `beginFrame` → `clear` → draw calls → `endFrame`. Drawing outside a
  begin/end pair is undefined per backend.
- **Rotation is in radians**, not degrees. `Transform::setRotation` stores
  degrees, so convert when wiring it to `drawSprite`.
- **Texture handle `0` means failure.** Always check the handle before drawing;
  `RenderSystem` skips drawing when `loadTexture` returns `0`.
- **`loadTexture` is cached by path** in the SDL backend, so per-frame calls are
  cheap and do not re-decode.
- **`drawColliderRect` uses center + signed offsets.** `RenderSystem` halves the
  `BoxCollider`'s full width/height before passing the offsets.
- **`pumpEvents` is non-blocking and single-call-per-frame.** Do not call it
  multiple times per frame or block inside the draw calls.
- **`SDL_Event` leaks nowhere.** `IInput` forward-declares it; concrete backends
  are the only files that include SDL, keeping the interface portable.