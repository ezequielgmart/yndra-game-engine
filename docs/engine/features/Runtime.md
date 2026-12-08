# Runtime (Main Loop Driver)

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [Runtime(IRenderer* renderer, IInput* input)](#41-runtimeirenderer-renderer-iinput-input)
   - [~Runtime()](#42-runtime)
   - [void run(Scene& scene)](#43-void-runscene-scene)
5. [The frame loop (step by step)](#5-the-frame-loop-step-by-step)
6. [Notes and edge cases](#6-notes-and-edge-cases)

---

## 1. What it is

`Runtime` is the **owner of the main loop**. It drives any `Scene` generically:
pump input, advance the fixed-step physics phase, run the per-frame update, then
render and present. It knows **nothing** about any specific game (e.g.
brick-breakers); it only orchestrates the engine backends against a `Scene`.

It lives in `aurora/sdk/runtime/runtime.h` / `.cpp` and is declared as
`class aurora::Runtime`.

## 2. Purpose

`Runtime` fulfills the role of **loop coordinator**:

- **Owns the loop timing.** It holds a `Clock` (real time between frames) and a
  `Time` (per-frame state exposed to gameplay), and implements the
  accumulator-based fixed-timestep pattern.
- **Wires input into the world.** Before looping, it injects the `IInput*` into
  the `Scene` *and* every object already created, making injection
  order-independent.
- **Runs the two update phases.** A **fixed** phase (`Scene::fixedUpdate`) driven
  by a constant `fixedDt` for deterministic physics, and a **per-frame** phase
  (`Scene::update`) for input and gameplay decisions.
- **Drives rendering.** Begins/clears/ends the frame and delegates drawing to a
  `RenderSystem`, plus an optional collider debug overlay.
- **Handles a runtime debug toggle.** Edge-triggered `Escape` flips the global
  `World` debug mode on/off.

It depends only on the abstract backends (`IRenderer`, `IInput`) and the `Scene`,
never on concrete SDL types.

## 3. How to use it

The engine constructs one `Runtime` with the renderer and input backends, builds
a `Scene`, and calls `run(scene)`, which **blocks until the user quits**.

### Example: full app lifecycle (engine-side)

```cpp
#include "runtime/runtime.h"
#include "scene/scene.h"

aurora::SDLRenderer renderer;  // concrete backends (IRenderer / IInput)
aurora::SDLInput    input;

if (!renderer.init("My Game", 800, 600)) {
    // handle startup failure
}

aurora::Scene scene;
// ... populate the scene: scene.createGameObject(...), add components, etc. ...

aurora::Runtime runtime(&renderer, &input);
runtime.run(scene);   // blocks until the user closes the window

renderer.shutdown();
```

## 4. API Reference

### 4.1 `Runtime(IRenderer* renderer, IInput* input)`

Stores **non-owning** pointers to the renderer and input backends. The engine
owns the actual backend objects; `Runtime` merely borrows them. Both may be
`nullptr` at construction, but `run` will refuse to loop if either is null.

**Example:**

```cpp
aurora::Runtime runtime(&renderer, &input); // borrow both backends
```

### 4.2 `~Runtime()`

Defaulted destructor. `Runtime` owns nothing that needs manual release — the
clock/time are value members and the backends are borrowed, so default cleanup is
sufficient.

**Example:**

```cpp
// Automatic: no manual teardown; renderer.shutdown() is still called by the owner.
```

### 4.3 `void run(Scene& scene)`

**Blocks until the user quits**, running the whole game loop against the given
`scene`. It never returns until `SDL_QUIT` is received (via
`renderer_->pumpEvents`). The `scene` is taken by non-owning reference.

Behavior:

- **Guards against missing backends:** if `renderer_` or `input_` is `nullptr`,
  it returns immediately (no loop).
- **Injects input (order-independent):** calls `scene.forEachObject(...)` to
  `setInput(input_)` on every **already-created** object, then
  `scene.setInput(input_)` so **future** objects get it automatically. This means
  objects behave identically whether created before or after `run`.
- **Sets up the loop constants:** `kMaxDt = 0.25f` (frame-delta clamp),
  `kFixedDt = 1.0f / 120.0f` (fixed physics step), an `accumulator = 0.0f`, and
  edge-detection state `escapeWasDown = false`.
- **Runs the loop** (see [The frame loop](#5-the-frame-loop-step-by-step)).

**Example:**

```cpp
aurora::Scene scene;
// ... setup ...
aurora::Runtime runtime(&renderer, &input);
runtime.run(scene); // blocks here until the window is closed
```

## 5. The frame loop (step by step)

Each iteration of `run`'s loop performs the following, in order:

1. **Pump events.** `running = renderer_->pumpEvents(*input_)` — returns `false`
   when the user requests quit, ending the loop.
2. **Debug toggle (edge-triggered).** Reads `input_->isKeyDown(Key::Escape)`.
   Only acts on the **false→true transition** (`escapeDown && !escapeWasDown`),
   then flips `World::instance().setDebugModeOn(!getDebugModeOn())` **once** and
   logs the new state. `escapeWasDown` is updated to the current state at the end
   of this block.
3. **Measure and clamp the frame delta.** `frameDelta = clock_.tick()`, clamped
   to `kMaxDt` (0.25 s) so a breakpoint or stall cannot teleport behaviors.
4. **Fixed phase.**

   ```cpp
   accumulator += frameDelta;
   while (accumulator >= kFixedDt) {
       scene.fixedUpdate(kFixedDt);   // physics + collision resolve
       accumulator -= kFixedDt;
   }
   ```

   Runs `0..N` fixed steps per frame, but **every step is the same `fixedDt`**, so
   behavior is identical across machines. Leftover fractional time stays in the
   accumulator for the next frame.
5. **Per-frame phase.** `time_.beginFrame(frameDelta, /*paused=*/false)` then
   `scene.update(time_.delta())` — runs **exactly once** per frame for input,
   gameplay decisions, and state that follows real time.
6. **Render.** `renderer_->beginFrame()`, `clear(Color{0,0,0,255})`,
   `renderSystem.draw(scene, *renderer_)`.
7. **Debug render (conditional).** If `World::instance().getDebugModeOn()` is
   true, `renderSystem.drawColliders(scene, *renderer_)` draws collider outlines.
8. **Present.** `renderer_->endFrame()`.

The full loop, condensed:

```cpp
while (running) {
    running = renderer_->pumpEvents(*input_);     // 1) events -> quit?

    // 2) edge-triggered Escape -> toggle World debug mode

    float frameDelta = clock_.tick();             // 3) real dt, clamped
    if (frameDelta > kMaxDt) frameDelta = kMaxDt;

    accumulator += frameDelta;                    // 4) fixed physics steps
    while (accumulator >= kFixedDt) {
        scene.fixedUpdate(kFixedDt);
        accumulator -= kFixedDt;
    }

    time_.beginFrame(frameDelta, false);          // 5) per-frame update
    scene.update(time_.delta());

    renderer_->beginFrame();                      // 6) render
    renderer_->clear(Color{0, 0, 0, 255});
    renderSystem.draw(scene, *renderer_);

    if (aurora::World::instance().getDebugModeOn()) { // 7) debug overlay
        renderSystem.drawColliders(scene, *renderer_);
    }

    renderer_->endFrame();                        // 8) present
}
```

## 6. Notes and edge cases

- **Backends are borrowed, not owned.** `Runtime` does not init or shutdown the
  renderer/input; the engine does. `Runtime` only calls into them.
- **`run` blocks and cannot be re-entered.** It returns only on quit (or
  immediately if a backend is `nullptr`). There is no pause/stop API on `Runtime`
  itself; pause is handled at the `Time`/gameplay layer.
- **Fixed timestep is the determinism guarantee.** Physics advances in constant
  `kFixedDt` steps (1/120 s), independent of framerate. To simulate faster/slower,
  **change `kFixedDt`, not the number of steps**. The variable `frameDelta` only
  affects gameplay/`Time`, never the physics step size.
- **Frame-delta clamp (`kMaxDt = 0.25s`).** Prevents huge deltas after a
  breakpoint or stalled frame from teleporting objects. Long stalls effectively
  cap the simulated catch-up; the accumulator will run at most `0.25 / fixedDt`
  steps in one frame.
- **Debug toggle is edge-triggered on purpose.** `isKeyDown` stays true while the
  key is **held**, so a toggle done naively would flip many times per second. Only
  the false→true transition acts, and the state is flipped **once**
  (`setDebugModeOn(!getDebugModeOn())`) — not with two if-statements, which would
  re-read the value and cancel out.
- **Debug print logic is inverted-looking.** In the current code, when debug mode
  is turned **off** it logs "debug mode on", and vice-versa. This is a cosmetic
  bug in the log messages only; the toggle itself is correct. (Note if you rely
  on those logs.)
- **Input injection is order-independent.** Objects created before `run` are
  wired via `forEachObject`; objects created after get input via
  `scene.setInput`. So `gameObject()->getInput()` is valid in both cases.
- **Physics ordering matters.** All integration (`scene.fixedUpdate`) happens
  inside the accumulator loop and, per step, collision resolution runs after
  positions settle — do not move collision detection into the per-frame phase.
- **Render is always presented.** Even during the fixed-step phase's absence
  (`0` steps on a very fast frame), the per-frame update and render still run once
  per iteration.
- **Loop is framerate-capped by the render backend.** VSync (configured in the
  `SDLRenderer`) determines the practical iteration rate; `Runtime` adapts via the
  accumulator regardless of the actual rate.