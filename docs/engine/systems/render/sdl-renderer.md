# SDLRenderer (Concrete SDL Rendering Backend)

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [bool init(const char* title, int width, int height) override](#41-bool-initconst-char-title-int-width-int-height-override)
   - [void shutdown() override](#42-void-shutdown-override)
   - [TextureHandle loadTexture(const std::string& path) override](#43-texturehandle-loadtextureconst-stdstring-path-override)
   - [void attachWindow(SDL_Window* window)](#44-void-attachwindowsdl_window-window)
   - [void beginFrame() override](#45-void-beginframe-override)
   - [void clear(Color c) override](#46-void-clearauroracolor-c-override)
   - [void drawSprite(TextureHandle tex, Rect src, Rect dst, float rotation, Color tint) override](#47-void-drawspriteauroratexturehandle-tex-aurorarect-src-aurorarect-dst-float-rotation-auroracolor-tint-override)
   - [void drawColliderRect(...) override](#48-void-drawcolliderrectfloat-x-float-y-float-left-float-top-float-right-float-bottom-auroracolor-tint-override)
   - [void drawColliderCircle(...) override](#49-void-drawcollidercirclefloat-cx-float-cy-float-radius-auroracolor-tint-override)
   - [void endFrame() override](#410-void-endframe-override)
   - [bool pumpEvents(IInput& input) override](#411-bool-pumpeventsauroraiinput-input-override)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`SDLRenderer` is the **concrete `IRenderer` backend built on SDL2**. It is the
only place (besides `SDLInput`) that includes SDL for rendering. It owns the SDL
window and renderer, loads and caches textures, draws sprites and collider debug
shapes, and pumps events each frame.

It lives in `aurora/sdk/systems/render/SDLRenderer.h` / `.cpp` and is declared as
`class SDLRenderer final : public aurora::IRenderer`.

## 2. Purpose

`SDLRenderer` fulfills the `IRenderer` contract using SDL2:

- **Owns the window and renderer** (`SDL_Window*`, `SDL_Renderer*`), created in
  `init` and released in `shutdown`.
- **Maps engine texture handles to SDL textures.** `TextureHandle` (`uint32_t`)
  is translated to an `SDL_Texture*` through a pool, so the engine never touches
  SDL types.
- **Caches textures twice:** by handle (pool) and by file path, so a sprite shared
  by many entities (e.g. 21 bricks) is decoded and uploaded only once.
- **Draws through accelerated, VSync-enabled rendering.**
- **Implements the frame lifecycle** and the **single event pump** that feeds key
  events into `IInput`.

## 3. How to use it

The engine creates one `SDLRenderer`, calls `init(...)` at startup, drives the
per-frame lifecycle, and calls `shutdown()` at exit. Game code never touches this
class directly; `RenderSystem` receives it as an `IRenderer&`.

### Example: full lifecycle (engine-side)

```cpp
#include "systems/render/SDLRenderer.h"
#include "systems/input/SDLInput.h"

SDLRenderer renderer;
aurora::SDLInput input;

if (!renderer.init("My Game", 800, 600)) {
    // handle startup failure
}

bool running = true;
while (running) {
    running = renderer.pumpEvents(input);        // 1) pump events -> input

    renderer.beginFrame();                       // 2) start frame
    renderer.clear(aurora::Color{20, 20, 30, 255});
    // ... renderSystem.draw(scene, renderer); ...
    renderer.endFrame();                         // 3) present
}

renderer.shutdown();
```

## 4. API Reference

### 4.1 `bool init(const char* title, int width, int height) override`

Initializes SDL video, creates a centered window with the given title/size, and
creates an **accelerated + VSync** `SDL_Renderer` for it. Returns `true` on
success. On any failure it logs the SDL error to `stderr`, cleans up whatever was
created, and returns `false`.

**Example:**

```cpp
if (!renderer.init("My Game", 800, 600)) {
    // window or renderer creation failed; abort
}
```

### 4.2 `void shutdown() override`

Releases all resources: destroys every texture in the pool, the SDL renderer, the
window, and finally calls `SDL_Quit()`. Call once at exit.

**Example:**

```cpp
renderer.shutdown(); // frees textures, renderer, window, and SDL
```

### 4.3 `TextureHandle loadTexture(const std::string& path) override`

Loads an image from disk and returns a `TextureHandle`, or `0` on failure.

Behavior:

- Returns early with `0` if the renderer is not initialized (`r == nullptr`).
- **Path cache:** if the path was already loaded, returns the existing handle
  without re-decoding (so a shared sprite is uploaded only once).
- Uses `IMG_Load` → `SDL_CreateTextureFromSurface`, freeing the surface
  immediately after.
- Assigns the next handle from a monotonically increasing counter starting at
  `1`, and stores `handle → SDL_Texture*` in the pool.

**Example:**

```cpp
const aurora::TextureHandle tex = renderer.loadTexture("assets/ball.png");
if (tex == 0) {
    // load failed; skip drawing this sprite
}
// Calling it again with the same path returns the cached handle.
const aurora::TextureHandle again = renderer.loadTexture("assets/ball.png");
```

### 4.4 `void attachWindow(SDL_Window* window)`

Extra SDL helper (not part of `IRenderer`): (re)creates the internal
`SDL_Renderer` for a given `SDL_Window*`, using accelerated + VSync flags. Useful
when the window is created elsewhere (e.g. shared with another subsystem) and the
renderer must attach to it afterward.

**Example:**

```cpp
// If the window is created outside this class:
SDL_Window* win = SDL_CreateWindow("My Game", 0, 0, 800, 600, SDL_WINDOW_SHOWN);
renderer.attachWindow(win); // builds the internal SDL_Renderer for this window
```

### 4.5 `void beginFrame() override`

Called once at the start of a frame. Currently a **no-op placeholder** reserved for
future per-frame backend state; implemented as required by `IRenderer`.

**Example:**

```cpp
renderer.beginFrame(); // no-op today; keeps the frame lifecycle explicit
```

### 4.6 `void clear(aurora::Color c) override`

Sets the draw color and clears the whole back buffer. No-op if the renderer is not
initialized.

**Example:**

```cpp
renderer.clear(aurora::Color{0, 0, 0, 255}); // black background
```

### 4.7 `void drawSprite(aurora::TextureHandle tex, aurora::Rect src, aurora::Rect dst, float rotation, aurora::Color tint) override`

Draws a sprite from a texture.

- Looks up `tex` in the pool; **silently returns if the handle is unknown**.
- If `src.w` and/or `src.h` are `<= 0`, it uses the **full texture size** (queried
  from SDL), so callers can pass an empty `src` to draw the whole image; only
  `dst` scaling matters.
- Uses `SDL_SetTextureColorMod` to apply the `tint` (RGB modulation).
- Converts `rotation` from **radians (IRenderer contract) to degrees** (SDL
  expects degrees) and draws with `SDL_RenderCopyEx`, no flipping.

**Example:**

```cpp
// Draw the whole texture, scaled to a 64x64 box, opaque and unrotated.
const aurora::Rect src{0.0f, 0.0f, 0.0f, 0.0f};      // empty -> full texture
const aurora::Rect dst{100.0f, 120.0f, 64.0f, 64.0f};

```cpp
// Rotation is in RADIANS here (converted to degrees internally).
renderer.drawSprite(tex, src, dst, 0.0f, aurora::Color{255, 255, 255, 255});
```

### 4.8 `void drawColliderRect(float x, float y, float left, float top, float right, float bottom, aurora::Color tint) override`

Draws a rectangle outline for a box collider.

- `x, y` is the **center**; `left/top/right/bottom` are **signed offsets relative
  to the center**.
- Converts to an `SDL_Rect` at `(x + left, y + top)` with size
  `(right - left, bottom - top)`, sets the draw color to `tint`, and draws the
  outline with `SDL_RenderDrawRect`. No-op if not initialized.

**Example:**

```cpp
// halfW/halfH come from a BoxCollider's full width/height.
renderer.drawColliderRect(centerX, centerY, -halfW, -halfH, halfW, halfH);
```

### 4.9 `void drawColliderCircle(float cx, float cy, float radius, aurora::Color tint) override`

Draws a circle outline for a circle collider using a **Bresenham-style midpoint
algorithm** (plots 8 symmetric points per step via `SDL_RenderDrawPoint`). No-op
if not initialized.

**Note:** the current implementation sets the color only in `drawColliderRect`,
not here; the circle is drawn with whatever draw color is currently set on the
SDLRenderer (red by default after a collider rect, otherwise the last `clear`
color). If you need a guaranteed color for the circle outline, set it before
calling.

**Example:**

```cpp
renderer.drawColliderCircle(ballX, ballY, ballRadius); // perimeter outline
```

### 4.10 `void endFrame() override`

Called once at the end of a frame. Presents the back buffer to the window via
`SDL_RenderPresent`. No-op if not initialized.

**Example:**

```cpp
renderer.endFrame(); // present the finished frame
```

### 4.11 `bool pumpEvents(aurora::IInput& input) override`

The **single, non-blocking event pump**, run once per frame. Drains all pending
SDL events with `SDL_PollEvent`:

- On `SDL_QUIT`, sets `keepRunning = false`.
- For every other event, forwards it to `input.handleSDLEvent(event)` so the
  input backend updates its key state.

Returns `false` when a quit was requested (`SDL_QUIT`), `true` otherwise.

**Example:**

```cpp
if (!renderer.pumpEvents(input)) {
    // the user closed the window; stop the loop
    running = false;
}
```

## 5. Notes and edge cases

- **Frame order is a contract.** Always: `pumpEvents` → `beginFrame` → `clear` →
  draw calls → `endFrame`. Drawing outside a begin/end pair is undefined.
- **Rotation units.** `IRenderer`/`drawSprite` document rotation in **radians**;
  the backend converts to degrees for SDL. Passing degrees would rotate far too
  much.
- **Texture handle `0` means failure.** Check the handle before drawing; unknown
  handles are ignored silently. Malformed/missing images log the `IMG_/SDL_` error
  to `stderr`.
- **Two-level texture cache.** `textureByPath` avoids re-decoding the same file;
  `texturePool` maps handles to SDL textures and is fully destroyed in
  `shutdown`.
- **`attachWindow` vs `init`.** `init` creates both window and renderer;
  `attachWindow` is for when the window is created elsewhere — calling it again
  destroys the previous internal `SDL_Renderer` first.
- **Uninitialized safety.** Most draw/clear/end methods early-return if the
  renderer is null, so calling them before a successful `init` will not crash.
- **Known limitation:** `drawColliderCircle` does not set the draw color to
  `tint` (only `drawColliderRect` does). If a specific outline color is required,
  set the SDL draw color before the call or extend the method.
- **`beginFrame` is a placeholder.** It intentionally does nothing today; it
  exists so per-frame setup can be added later without changing callers.