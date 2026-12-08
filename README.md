# Indra

> A C++ game-object + component engine with embedded Python scripting, focused on
> 2D games, with a modern editor and standalone `.exe`
> distribution.
>
> Working title — the name may change in the future.

---

## Table of Contents

- [Why This Project](#why-this-project)
- [What It Aims to Be](#what-it-aims-to-be)
- [Architecture Overview](#architecture-overview)
- [Key Technical Decisions](#key-technical-decisions)
- [Planned Features](#planned-features)
- [Project Status](#project-status)
- [Repository Structure (Planned)](#repository-structure-planned)
- [Documents](#documents)
- [License](#license)
- [Dependencies](#dependencies)

---

## Why This Project

Engine tooling for 2D game development has a clear gap:

- **Pygame** and **Arcade** are great libraries, but they have **no built-in editor**.
- Engine-like tools such as **Ursina** are **3D** and not **editor-friendly**.
- **Godot** and **Unity** are excellent, but they are **not built to hand the heavy
  lifting to C++ while exposing a thin scripting layer**.

There is room for a product that combines three things:

1. A **clean, game-object + component engine** written from scratch in **C++**, designed
   so game logic can be written in **embedded Python** (`CustomBehaviour` subclasses) while
   performance-critical work stays in C++.
2. A **modern, friendly data editor** (hierarchy, inspector, asset browser, level
   viewport with a runtime) inspired by RPG Maker.
3. **Standalone distribution**: games packaged as runnable `.exe` files.

The goal is to make it **easy and pleasant to build games** without sacrificing good
engineering (composition over inheritance, data/logic separation), **C++-grade performance**,
or developer experience.

---

## What It Aims to Be

A complete game engine and editor ecosystem built around a C++ core with embedded Python
scripting:

- **Game-object + component core** written in **C++** (the engine is a container of
  `GameObject`s and `Component`s; composition over inheritance).
- **Embedded Python scripting layer**: gameplay authors subclass `CustomBehaviour` (in
  Python) to write per-entity logic, while the engine keeps the heavy lifting — the main
  loop, rendering, input, physics/collision, and component dispatch — in C++. Engine
  components (`Transform`, `Body2D`, `SpriteRender`, colliders, …) are C++; user behavior
  is Python.
- **2D layer** on top of the core (transforms, sprites, simple AABB/circle physics).
- **Runtime** that can be packaged as a distributable `.exe` with `.pack` assets
  (a single bundled asset archive, no loose files or system Python required).
- **Static data editor** (hierarchy, inspector, asset browser, and a viewport that paints
  the level statically — tiles, sprites, gizmos, grid — and edits JSON level and prefab
  files). The **Play** button runs the level inside the viewport.

---

## Architecture Overview

The engine is split into a **single authoritative C++ runtime** (with an embedded Python
scripting layer) and a **web-tech data editor** that edits JSON files and paints a static
preview.

```
┌──────────────────────────────────────────────────────────────┐
│ RUNTIME (C++ core, SDL backend, embedded Python)              │
│                                                               │
│  game_objects/     GameObject: owns 1 component per type       │
│  scene/            Scene: owns objects, drives update/physics │
│  runtime/          Runtime: owns the main loop                │
│  world/            World (singleton) + EventBus               │
│  clock/            Clock (real time) + Time (per-frame dt)    │
│  components/       Component base, Transform, Body2D,          │
│                    SpriteRender, Colliders, CustomBehaviour,   │
│                    ComponentRegistry                          │
│  systems/render/   IRenderer + SDLRenderer + RenderSystem      │
│  systems/input/    IInput + SDLInput                          │
│  systems/physics/  BasicPhysicsSystem (detect + resolve)      │
│  scripting/        Embedded Python: CustomBehaviour bindings  │
│  packaging/        .exe + .pack bundle (assets + scripts)     │
└──────────────────────────────────────────────────────────────┘
                            ▲
                            │ JSON level/prefab files
                            │ + .pack assets + Play (spawn)
                            ▼
┌──────────────────────────────────────────────────────────────┐
│ EDITOR (Electron + React + TypeScript + Tailwind)             │
│  - Static data editor (no simulation)                         │
│  - Hierarchy, Inspector, Asset browser                        │
│  - Viewport (PixiJS): paints tiles, sprites, gizmos, grid     │
│  - Play: runs the level in the viewport via the runtime       │
│  - Projects: typed, versioned JSON levels and prefabs         │
└──────────────────────────────────────────────────────────────┘
```

The runtime core is built on a small set of well-defined pieces:

- **`GameObject`** — a plain container that owns its components (one component per type,
  keyed by `std::type_index`). No game logic lives here.
- **`Component`** — the abstract base with four lifecycle hooks (`onInit`, `onUpdate`,
  `onFixedUpdate`, `onCollisionEnter`). `CustomBehaviour` derives from it and is the base
  class for user gameplay code.
- **`Scene`** — owns all game objects, assigns monotonic IDs, attaches a mandatory
  `Transform`, and fans out the per-frame (`update`) and fixed-step (`fixedUpdate`) hooks.
- **`Runtime`** — owns the main loop: pump events → fixed-timestep physics → per-frame
  update → render → present, with a clamped delta and an accumulator.
- **Systems** — `RenderSystem` (draws `Transform` + `SpriteRender`, plus collider debug),
  `BasicPhysicsSystem` (detect + resolve contacts), and the `IRenderer`/`IInput` backends
  (concrete SDL implementations keep SDL out of the engine).
- **`World`** — a global singleton for the active `Scene` and debug mode; **`EventBus`** —
  a global, type-safe synchronous publish/subscribe bus.

**Strengths of this design:**
- The **C++ runtime is the single source of truth** for game behavior; Python scripts are
  the scripting layer written on top of it.
- The **editor never simulates**, only edits data and paints a static preview.
- The **contract is just JSON files + `.pack` assets + a spawned/runnable process** — simple
  and robust.
- Heavy work (loop, rendering, input, physics) runs in **C++**; game logic stays in
  **Python**, so iteration is fast without giving up performance.
- The editor is **web-tech**: modern, fast, polished (key to attracting users).

---

## Key Technical Decisions

| # | Decision | Choice | Rationale |
|---|---|---|---|
| 1 | Engine model | **Game-object + component core in C++** | Composition over inheritance; one component per type; dispatch stays in C++ |
| 2 | Scripting | **Embedded Python** (`CustomBehaviour` subclasses) | Fast iteration for gameplay; heavy work stays in C++ |
| 3 | Editor model | **Static data editor**: paints levels statically, edits JSON | No embedded simulation; editor and runtime never diverge in logic |
| 4 | Rendering backend | **SDL** behind `IRenderer` | Accelerated, VSync, backend-agnostic; concrete backend keeps SDL isolated |
| 5 | Editor↔runtime contract | **JSON files + `.pack` assets** | Simple, robust; JSON + pack are the single contract |
| 6 | Platform support | **Cross-platform**, **Windows-first** | Consistent with the `.exe` distribution goal |
| 7 | Input model | **State + single event pump** | `IInput` stores held state; one non-blocking pump per frame feeds it |
| 8 | Abstractions | **Platform, IRenderer, IInput** | Keep SDL (and future backends) from locking the project in |
| 9 | Editor stack | **Electron + React + TypeScript + Tailwind + PixiJS** | Modern, fast UI; maximizes developer productivity |
| 10 | Distribution | **Packaged `.exe` + `.pack`** | Users run games with assets bundled; no Python install required |
| 11 | License | **MPL-2.0** (engine/editor), plus bundled dependency licenses | File-level copyleft; commercial use allowed |

Full details:
- [Architecture and vision decisions](./docs/PROJECT_VISION.md)
- [Engine documentation](./docs/engine) — components, systems, and features.

---

## Planned Features

### Engine (C++ core)
- [x] **Clock & Time**: monotonic frame delta and per-frame `dt` with pause support.
- [x] **GameObject + Component**: one component per type, lifecycle hooks, name-based creation.
- [x] **Scene**: owns objects, monotonic IDs, mandatory `Transform`, update/fixed dispatch.
- [x] **Runtime**: main loop with fixed-timestep physics + clamped per-frame delta.
- [x] **IRenderer / SDLRenderer / RenderSystem**: backend-agnostic sprite + collider drawing.
- [x] **IInput / SDLInput**: keyboard state with a single per-frame event pump.
- [x] **Body2D + BasicPhysicsSystem**: velocity integration and AABB/circle collision resolve.
- [x] **World + EventBus**: global services and type-safe publish/subscribe.
- [ ] **Embedded Python scripting**: `CustomBehaviour` subclasses in Python, bridged to the
  C++ component pipeline.
- [ ] **2D layer expansion**: camera, rotation/scale consumption in rendering.
- [ ] **JSON format**: typed, versioned level and prefab files shared between editor and runtime.

### Editor
- [ ] **Scene hierarchy** panel.
- [ ] **Inspector** for editing component data (written to JSON).
- [ ] **Static 2D level viewport** (PixiJS) with tiles, sprites, gizmos, grid.
- [ ] **Play/Stop** runs the level in the viewport.
- [ ] **Asset browser**, gizmos, drag & drop, undo/redo, multi-scene support.

### Distribution
- [ ] **`.exe` packaging** with **`.pack` assets** (single bundled archive).
- [ ] Bundled runtime + embedded Python (no system-wide install required).

---

## Project Status

**This project is in early development.** The roadmap and honest expectations are documented in
[docs/PROJECT_VISION.md](./docs/PROJECT_VISION.md).

High-level roadmap:

| Phase | Focus |
|---|---|
| **0 — Foundations** | Monorepo layout, JSON level/prefab format |
| **1 — C++ Core** | Clock/Time, GameObject, Component, Scene, Runtime |
| **2 — Systems** | SDL render/input, RenderSystem, Body2D + physics |
| **3 — Scripting** | Embedded Python `CustomBehaviour` layer |
| **4 — Editor** | Hierarchy, inspector, static viewport, Play, JSON save/load |
| **5 — RPG Maker-Style Editor** | Asset browser, gizmos, drag & drop, undo/redo, multi-scene |
| **6 — Distribution & Polish** | `.exe` + `.pack` packaging, docs, examples, CI |

> **Reality check:** this is a large project — months, not weeks. It is worth it if the goal is
> to **build** an engine and editor (learning / product), not merely to make a game quickly
> (for that, Godot is the rational choice).

---

## Repository Structure (Planned)

```
aurora/sdk/            # C++ core
  clock/               # Clock + Time
  game_objects/        # GameObject
  scene/               # Scene
  runtime/             # Runtime (main loop)
  world/               # World singleton + EventBus
  components/          # Component base, Transform, Body2D, SpriteRender,
                       #   Colliders, CustomBehaviour, ComponentRegistry
  systems/render/      # IRenderer + SDLRenderer + RenderSystem
  systems/input/       # IInput + SDLInput
  systems/physics/     # BasicPhysicsSystem
scripting/             # Embedded Python bindings (CustomBehaviour)
packaging/             # .exe + .pack bundler

editor/                # Electron + React + TypeScript + Tailwind + PixiJS
shared-schema/         # Typed, versioned JSON level/prefab format
```

---

## Documents

- [PROJECT_VISION.md](./docs/PROJECT_VISION.md) — goal, architecture decision, problems, roadmap.
- [Engine documentation](./docs/engine) — components, systems, and features:
  - Components: `Component`, `Transform`, `Body2D`, `SpriteRender`, colliders, `CustomBehaviour`,
    `ComponentRegistry`.
  - Systems: `IRenderer` / `SDLRenderer` / `RenderSystem`, `IInput` / `SDLInput`, `BasicPhysicsSystem`.
  - Features: `Clock & Time`, `EventBus`, `GameObject`, `Runtime`, `Scene`, `World`.

---

## License

This project's engine and editor code are licensed under the **Mozilla Public License 2.0
(MPL-2.0)**.

MPL-2.0 was chosen deliberately as a balance between openness and real-world usability:

- **Commercial use is encouraged.** Games and projects built with the engine may keep their
  own code closed — you are free to ship commercial, proprietary titles on top of the engine.
- **The core stays open.** Any improvements to the engine's own source files must remain open
  under MPL-2.0, so enhancements to the core flow back to the community.
- **File-level copyleft.** MPL-2.0 applies per source file rather than to the whole project,
  which keeps the engine open without "infecting" the user's game code.

In short: the engine is a commons that keeps improving, while creators stay free to build and
sell what they make with it.

See the [LICENSE](./LICENSE) file for the full license text.

---

## Dependencies

This engine is written in **C++** with an **embedded Python** scripting layer and uses **SDL**
behind its `IRenderer` / `IInput` backends.

- **SDL** is used as the rendering and input backend, isolated behind the
  `IRenderer` / `IInput` interfaces (see `SDLRenderer` and `SDLInput`).
- The engine's own code remains under the **MPL-2.0**. Third-party libraries (SDL, the
  embedded Python runtime, and any other bundled dependency) retain their own licenses, which
  are listed here:

  <!-- TODO: List each bundled third-party dependency and its license here,
       e.g.:
       - SDL2 — zlib license
       - Python (embedded runtime) — PSF license
       -->
  - *(to be filled in)*

- The project reserves the **`IRenderer`** and **`IInput`** interfaces, so the backend could be
  migrated in the future without affecting game code.

See the [LICENSE](./LICENSE) file for the full license text.