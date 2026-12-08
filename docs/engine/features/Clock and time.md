# Clock & Time (Frame Timing)

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [Clock::Clock()](#41-clockclock)
   - [float Clock::tick()](#42-float-clocktick)
   - [void Time::beginFrame(float dt, bool paused)](#43-void-timebeginframefloat-dt-bool-paused)
   - [float Time::delta() const](#44-float-timedelta-const)
   - [float Time::elapsed() const](#45-float-timeelapsed-const)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

The `aurora/sdk/clock` module provides the engine's **frame timing primitives**.
It is split into two small, focused classes:

- `Clock` — a **monotonic, high-resolution time source** that produces the
  per-frame delta. It lives in `aurora/sdk/clock/clock.h` / `.cpp` and is declared
  as `class aurora::Clock`.
- `Time` — the **per-frame time state** consumed by gameplay (delta, elapsed, and
  pause handling). It lives in `aurora/sdk/clock/time.h` / `.cpp` and is declared
  as `class aurora::Time`.

`Clock` is deliberately **not an interface**: unlike the renderer or input, the
time source does not change per backend, so there is no need to abstract it behind
a virtual base. `Time` is the abstraction worth having, and it is what gameplay
code depends on.

## 2. Purpose

This module fulfills two related but separate responsibilities:

- **Produce an accurate per-frame delta.** `Clock` uses
  `std::chrono::steady_clock` (monotonic — it never jumps backwards on system
  clock adjustments, which is exactly what a frame delta needs) to return the
  seconds elapsed since the previous `tick()`.
- **Expose frame timing to gameplay.** `Time` stores the current `dt` and the
  summed `elapsed` time, and applies the **pause semantics**: when paused, `dt`
  is forced to `0` (so movement freezes naturally via `speed * 0 == 0`) while
  rendering and the update loop continue to run, and `elapsed` stops growing.

Separating the two means consumers can depend on `Time` (a controlled, injectable
`dt`) without ever touching the real clock — which makes tests able to inject a
fake `dt` and lets the game pause without modifying every behavior.

## 3. How to use it

The engine owns a single `Clock` and a single `Time`. Each frame it calls
`Clock::tick()` to obtain the real delta, then feeds it into `Time::beginFrame()`
to apply pause logic. Gameplay code reads `Time::delta()` / `Time::elapsed()`; it
never touches `Clock` directly.

### Example: full timing lifecycle (engine-side)

```cpp
#include "clock/clock.h"
#include "clock/time.h"

aurora::Clock clock;
aurora::Time  time;

bool paused = false;

while (running) {
    const float rawDt = clock.tick();          // 1) real seconds since last frame

    time.beginFrame(rawDt, paused);            // 2) apply pause + accumulate elapsed
    const float dt = time.delta();             //    0.0f when paused

    // ... update systems with dt, render, etc. ...
}
```

## 4. API Reference

### 4.1 `Clock::Clock()`

Constructs the clock and captures the **starting timestamp** immediately, so the
first `tick()` measures from construction time. It also caches
`ticksPerSecond` once, since the ratio is constant for the whole process
lifetime (avoiding repeated conversion math each frame).

**Example:**

```cpp
aurora::Clock clock; // reference point set to "now"
```

### 4.2 `float Clock::tick()`

Returns the **seconds elapsed since the previous call** to `tick()`, and updates
the internal reference point to "now". Because the reference point is captured in
the constructor, **the first call returns roughly the time since construction**
(typically a very small value; call `tick()` once and discard it if you need the
first real frame delta to start clean).

Behavior:

- Reads the current `steady_clock` tick count.
- Computes the delta in `double` (to reduce floating-point drift across frames) and
  downcasts to `float` once at the end.
- Stores the raw `int64_t` tick count (not a float) between frames to avoid float
  drift.

**Example:**

```cpp
const float dt = clock.tick(); // seconds since last tick (0 on the very first call)
```

### 4.3 `void Time::beginFrame(float dt, bool paused)`

Starts a new frame. Sets `delta_` to `dt`, or to `0.0f` when `paused` is `true`.
When **not** paused, it also adds the delta to the internal `elapsed_` accumulator.

Key behavior:

- **Pausing zeroes `dt` instead of skipping the update call.** Components keep a
  simple contract — `onUpdate` always runs with a valid `dt` — and movement stops
  naturally because `speed * 0 == 0`.
- **`elapsed` does not grow while paused**, since paused frames contribute nothing.

**Example:**

```cpp
time.beginFrame(rawDt, /*paused=*/false); // normal frame: dt applied, elapsed grows
time.beginFrame(rawDt, /*paused=*/true);  // paused frame: dt == 0, elapsed frozen
```

### 4.4 `float Time::delta() const`

Returns **this frame's `dt`** (the value stored by the most recent
`beginFrame`). Returns `0.0f` when the current frame is paused.

**Example:**

```cpp
const float dt = time.delta();      // use this for movement, timers, etc.
player.x += player.vx * dt;         // dt is 0 when paused -> no movement
```

### 4.5 `float Time::elapsed() const`

Returns the **summed `dt` since start**, excluding paused frames. Useful for
animations, cooldowns, or any game-time counter that should freeze when paused.

**Example:**

```cpp
const float t = time.elapsed();     // total unpaused game time in seconds
const float animPhase = t * 2.0f;   // animation driven by game time
```

## 5. Notes and edge cases

- **`Clock` is not an interface by design.** The time source does not vary per
  backend, so it is a concrete class. If you need a controllable `dt` in tests,
  inject values into `Time::beginFrame` rather than faking `Clock`.
- **Monotonic guarantee.** `steady_clock` never jumps backwards on system clock
  changes (e.g. NTP adjustments, DST), so `tick()` will never return a negative
  delta due to clock adjustments. It does **not** guard against an exceptionally
  large delta (e.g. the process was suspended); clamp the result at the
  engine/update level if your physics needs a maximum step.
- **First `tick()` semantics.** The constructor captures the reference point, so
  the first `tick()` returns the time since construction. If you need the first
  frame delta to be exactly `0`, call `tick()` once after construction and discard
  the result, or track a "first frame" flag in the engine.
- **Integer tick storage avoids drift.** The delta is computed from raw `int64_t`
  tick counts in `double`, then converted to `float` once — this keeps precision
  high across many frames even at high frame rates.
- **Pause does not stop the loop.** Paused frames still run `beginFrame`; they
  simply produce `delta() == 0` and freeze `elapsed()`. Rendering and the update
  loop continue, which is what allows a paused game to still draw (e.g. pause
  menus).
- **`elapsed()` excludes paused time.** It accumulates only unpaused `dt`, so it
  reflects *game time*, not wall-clock time. Use a raw `Clock` (or both) if you
  need wall-clock duration.
- **`dt` is per-call, not per-frame-rate-normalized.** `tick()` returns absolute
  seconds; it does not target a fixed timestep. Fixed-timestep logic, if required,
  must be built on top of the raw `dt`.