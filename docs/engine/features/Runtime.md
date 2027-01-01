# Runtime (Main Loop Driver)

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [Runtime(IRenderer* renderer, Color clearColor)](#41-runtimeirenderer-renderer-color-clearcode)
   - [~Runtime()](#42-runtime)
   - [void run()](#43-void-run)
5. [The frame loop (step by step)](#5-the-frame-loop-step-by-step)
6. [Notes and edge cases](#6-notes-and-edge-cases)

---

## 1. What it is

`Runtime` is the **owner of the main loop**. It drives any `Scene` generically:
pump input, advance the fixed-step physics phase, run the per-frame update, then
render and present. It knows **nothing** about any specific game (e.g.
brick-breakers); it only orchestrates the engine backends against a `Scene`.

It lives in `aurora/sdk/runtime/runtime.h` / `.cpp` and is declared as
`class aurora::Runtime`. It is constructed and run by `BootstrapRun` (see
[`Bootstrap.md`](./Bootstrap.md)); games do not create a `Runtime` by hand.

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

In practice the engine constructs one `Runtime` through `BootstrapRun`, which
builds the backends, loads `project.json` and passes the clear color in:

```cpp
aurora::BootstrapOptions opts;                  // defaults: read project.json
opts.clearColor = aurora::Color{0, 0, 0, 255};  // optional; this is the default
return aurora::BootstrapRun(opts);              // blocks until the user quits
```

Internally `BootstrapRun` does the equivalent of:

```cpp
aurora::Runtime runtime(&renderer, opts.clearColor);
runtime.run();   // blocks until the user closes the window
```

## 4. API Reference

### 4.1 `Runtime(IRenderer* renderer, Color clearColor)`

Stores a **non-owning** pointer to the renderer and the frame clear color. The
engine owns the backend objects; `Runtime` merely borrows the renderer. The
clear color is optional and defaults to `Color{0, 0, 0, 255}` (opaque black) so
existing callers keep compiling.

**Example:**

```cpp
aurora::Runtime runtime(&renderer, aurora::Color{20, 20, 30, 255});
aurora::Runtime defaultRuntime(&renderer);  // clearColor defaults to black
```

### 4.2 `~Runtime()`

Shuts Python down, detaches the `ResourcesManager` from `World`, and clears the
resources manager **while the renderer is still alive**, so GPU textures are
freed safely. The backends themselves are still shutdown by their owner
(`BootstrapRun`).

### 4.3 `void run()`

**Blocks until the user quits**, running the whole game loop against the scenes
held by `World`. It never returns until `SDL_QUIT` is received (via
`renderer_->pumpEvents`). There is no `scene` parameter: scenes are owned by
`World` and iterated every frame.

Behavior:

- **Guards against a missing renderer:** if `renderer_` is `nullptr`, it returns
  immediately (no loop).
- **Injects input (order-independent):** calls `scene.forEachObject(...)` to
  `setInput(input_)` on every **already-created** object, then
  `scene.setInput(input_)` so **future** objects get it automatically.
- **Sets up the loop constants:** `kMaxDt = 0.25f` (frame-delta clamp),
  `kFixedDt = 1.0f / 120.0f` (fixed physics step), an `accumulator = 0.0f`, and
  edge-detection state `escapeWasDown = false`.
- **Runs the loop** (see [The frame loop](#5-the-frame-loop-step-by-step)).

## 5. The frame loop (step by step)

Each iteration of `run`'s loop performs the following, in order:

1. **Pump events.** `running = renderer_->pumpEvents(*input_)` — returns `false`
   when the user requests quit, ending the loop.
2. **Debug toggle (edge-triggered).** `Escape` flips
   `World::instance().setDebugModeOn(!getDebugModeOn())` **once**.
3. **Measure and clamp the frame delta.** `frameDelta = clock_.tick()`, clamped
   to `kMaxDt` (0.25 s).
4. **Fixed phase.** `accumulator += frameDelta`; while `accumulator >= kFixedDt`,
   run `scene.fixedUpdate(kFixedDt)` and `BasicPhysicsSystem::step` for every
   scene.
5. **Per-frame phase.** `time_.beginFrame(frameDelta, false)` then
   `scene.update(time_.delta())`.
6. **Render.** `renderer_->beginFrame()`, `renderer_->clear(clearColor_)`,
   `renderSystem.draw(scene, *renderer_)` for every scene.
7. **Debug render (conditional).** If `World::instance().getDebugModeOn()` is
   true, `renderSystem.drawColliders(...)` draws collider outlines.
8. **Present.** `renderer_->endFrame()`.

The condensed loop:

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
    renderer_->clear(clearColor_);                //    uses the injected color
    renderSystem.draw(scene, *renderer_);

    if (aurora::World::instance().getDebugModeOn()) { // 7) debug overlay
        renderSystem.drawColliders(scene, *renderer_);
    }

    renderer_->endFrame();                        // 8) present
}
```

## 6. Notes and edge cases

- **Backends are borrowed, not owned.** `Runtime` does not init or shutdown the
  renderer; `BootstrapRun` does. `Runtime` only calls into them.
- **Clear color is injected.** The loop no longer hard-codes `{0,0,0,255}`; it
  uses the `clearColor_` passed to the constructor (default black).
- **`run` blocks and cannot be re-entered.** It returns only on quit (or
  immediately if the renderer is `nullptr`).
- **Fixed timestep is the determinism guarantee.** Physics advances in constant
  `kFixedDt` steps (1/120 s), independent of framerate.
- **Frame-delta clamp (`kMaxDt = 0.25s`).** Prevents huge deltas after a
  breakpoint or stalled frame from teleporting objects.
- **Debug toggle is edge-triggered on purpose.** `isKeyDown` stays true while the
  key is **held**, so only the false→true transition acts.
- **Input injection is order-independent.** Objects created before `run` are
  wired via `forEachObject`; objects created after get input via
  `scene.setInput`.
- **Physics ordering matters.** Collision resolution runs after positions
  settle inside the fixed phase.
- **Render is always presented.** Even if `0` fixed steps run on a fast frame,
  the per-frame update and render still run once per iteration.
- **Loop is framerate-capped by the render backend.** VSync (configured in
  `SDLRenderer`) determines the practical iteration rate; `Runtime` adapts via
  the accumulator regardless of the actual rate.
```
