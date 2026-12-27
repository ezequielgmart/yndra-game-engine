# Roadmap — Aurora (core) and Yndra (editor)

> **Naming:** **Aurora** is the C++ core (`aurora/sdk`, namespace `aurora`).
> **Yndra** is the product/editor built on top of Aurora.
>
> This document describes the order of work: the demos that validate the core,
> when to start the editor, and the construction phases. It is not a list of
> versions and contains no dates; it is a sequence with entry and exit criteria.

---

## Table of Contents

1. [Guiding principle](#1-guiding-principle)
2. [Core validation demos](#2-core-validation-demos)
3. [CLI tools](#3-cli-tools)
4. [Project phases](#4-project-phases)
5. [Suggested final order](#5-suggested-final-order)
6. [Risks and decision gates](#6-risks-and-decision-gates)

---

## 1. Guiding principle

The demos are not a portfolio: they are **stress tests for the core**. Each one
is chosen because it breaks something different (input, hierarchy, physics,
render, performance, scripting). The Aurora API is considered unstable until
demos 1–6 are complete.

The Yndra editor opens **after** demo 6. Before that, only its foundation is
built (stable data formats + a CLI validator), not any interface.

Rationale: an editor freezes the APIs it consumes. Opening the inspector before
the core API has been tested means rewriting it twice.

A CLI tool is also a **public API**: if `validate` exposes the JSON format, that
format is frozen just as much as if the editor exposed it. That is why the CLI
is not a way to "start the editor little by little" — it is starting the editor
through the back door, so the ordering matters just the same.

---

## 2. Core validation demos

Each demo states which core capability it validates. None of demos 1–6 needs the
editor.

- [ ] **1. Block Breakers** — current state. Validates: GameObject/Component,
      Scene, JSON levels, Python `CustomBehaviour`, AABB collisions, prefabs, UI
      with `RectTransform`/`UIFlat` and EventBus.
- [ ] **2. Snake (Google-like)** — validates: grid/tile logic, directional input,
      dynamic spawn/despawn, simple game state.
- [ ] **3. Asteroids** — validates: screen wrap-around, rotation actually
      consumed in render, many ephemeral entities, basic camera.
- [ ] **4. Space Invaders** — validates: parent/child hierarchy, enemies in
      formation, waves, bullet triggers.
- [ ] **5. Platformer (Mario-like)** — validates: platformer physics (one-way
      platforms, gravity, jumps), frame animation, camera that follows the
      player.
- [ ] **6. Bullet hell (Touhou-like)** — validates: performance with thousands
      of projectiles, batching, pooling, high-speed collisions and
      lightweight, repeatable scripting.

> When demo 6 is complete, Aurora's 2D API is considered **frozen** for the
> editor.

---

## 3. CLI tools

One single tools executable with subcommands — not several separate utilities.
Rationale:

- It shares the load/parse code with Aurora, without duplicating `json_handler`
  or `SceneManager`.
- One `CMakeLists` target, one place to add subcommands.
- The level validator needed in Phase A comes from here and is later reused by
  the editor as its "safe save" core.

### Tools worth building, in order of need

**Phase A (before demo 6)**

- [ ] **`validate`** — loads a level/prefab/project.json from the console and
      reports errors entity by entity. This is the only blocking one: without it
      the editor will have no reliable "safe save".
- [ ] **`inspect`** — prints a level's tree (hierarchy, components, resolved
      types). Useful for debugging demos 5 and 6 without opening anything.

**Useful but not urgent**

- [ ] **`index`** — regenerates `assets_index.json` (and the derived
      `scripts_index.json` / `prefabs_index.json`) without starting the game.
      Today `ResourcesManager::scanAssets()` rebuilds them on every `run()`;
      having it as a command avoids launching the game just to refresh the index.
- [ ] **`scaffold new-level / new-prefab / new-script`** — templates with the
      correct format. Reduces human error when writing JSON by hand during
      demos 2–6.

**Do not build yet**

- Anything named `play`, `cook` or `pack`. Those belong to Phase D and depend on
  the editor existing.

### Entry criteria (the trap to avoid)

`validate` can start **now**, because the JSON format already exists and this
only documents it. But `inspect` and `scaffold` should wait until demos 4–5,
when it is known whether the format needs `parent`, `prefab` and
`UIFlat`/`RectTransform` components in their current shape or not.

Concrete plan:

- **Now:** `validate` only. One subcommand, one target, no over-engineering.
- **After demo 5:** add `inspect` + `index`.
- **After demo 6:** add `scaffold` and freeze the format with a version number.
- **Afterwards:** the v1 editor reuses that same code as its load/save layer.

---

## 4. Project phases

### Phase A — Editor foundation (before demo 6)

This is not the editor: it is what the editor will need once it exists. Done in
parallel with demos 5–6.

- [ ] Freeze and **version** the level and prefab JSON format.
- [ ] Close the core API the editor will consume: `ComponentRegistry`,
      `SceneManager`, active scene in `World`.
- [ ] **CLI JSON validator** (see [CLI tools](#3-cli-tools)): loads a level and
      reports errors entity by entity. It later becomes the editor's save core.

**Exit criterion:** a valid level and an invalid level are both diagnosed from
the console with clear messages, without any graphical interface.

### Phase B — Yndra Editor v1 (Windows, C++)

Starts when demo 6 is complete. Mandatory internal order:

- [ ] **Static viewport** (paints the level, no simulation).
- [ ] **Inspector** (edit component data and write it back to JSON).
- [ ] **Scene Hierarchy** (entity tree, with `parent`/`children`).
- [ ] **Open VS Code** from the entity/selection to edit the script.
- [ ] **Save** back to the JSON files.

No *Play* button inside the viewport in v1. It is added only once v1 has
survived a real demo (demo 7 is the test).

**Exit criterion:** build a complete level from scratch with the editor and run
it with the runtime without editing JSON by hand.

### Phase C — Demos that need the editor (in parallel with Phases B/D)

- [ ] **7. Visual novel (demo)** — almost entirely data (dialogues, branches,
      assets). Validates the data editor and the dialogue inspector.
- [ ] **8. JRPG (Forgotten Lands)** — validates maps, deep hierarchy, inventory
      and an advanced inspector.

### Phase D — Distribution and packaging

Addressed once at least one complete playable demo exists (7 or 8).

- [ ] **Project export (cook)** with `.pack` files to protect assets and code.
- [ ] **Android** export.
- [ ] **Third-party framework** support.

---

## 5. Suggested final order

```
1. Block Breakers ──► 2. Snake ──► 3. Asteroids ──► 4. Space Invaders
      ──► 5. Platformer ──► 6. Bullet hell
      ──► [Phase A: freeze JSON + CLI validator]
      ──► [Phase B: Yndra Editor v1]  ◄── the editor starts here
      ──► 7. Visual novel ──► 8. JRPG
      ──► [3D decision gate]
      ──► 9. DOOM Clone (3D)
      ──► [Phase D: .pack + Android + frameworks]
```

Summary: **the editor must start when demo 6 is complete**, once the 2D API is
frozen. It can run alongside demos 7 and 8, which are the ones that really need
it.

---

## 6. Risks and decision gates

### Demo 9 (DOOM Clone) is a product fork

Aurora is today a 2D core: `Transform` with no 3D matrix, `RenderSystem` with 2D
`drawSprite`, AABB/circle collisions and an `IRenderer` with no concept of depth
or mesh. A DOOM clone requires:

- 3D in the renderer (2.5D raycasting or real mesh), which will likely break the
  `IRenderer` contract.
- 3D physics and collisions.

That is a project of months on its own and **may invalidate part of the API the
editor will have frozen**. That is why demo 9 is not used to justify the editor:
it is placed at the end, after a decision gate.

**3D decision gate — options:**

1. Aurora stays a 2D core and 3D lives in a parallel module.
2. The core generalizes to 3D (rework `IRenderer`, `Transform`, physics).

This decision is taken **after** demo 8 and **before** starting demo 9.

### Other risks

- **Opening the editor before demo 6** → freezing APIs that will change and
  rewriting the inspector.
- **Adding *Play* in the viewport too early** → mixing simulation with data
  editing and duplicating the logic on both sides.
- **Freezing the JSON format without versioning** → painful migrations when the
  editor and levels stop matching.

```cpp
#include "components/component_base.h"
#include "components/transform/transform.h"

namespace aurora {

class DriftRight : public Component {
public:
    using Component::Component;

    void onUpdate(float dt) override {
        if (auto* t = getOwner()->getComponent<Transform>()) {
            t->setX(t->getX() + 120.0f * dt);
        }
    }
};

} // namespace aurora

AURORA_REGISTER_COMPONENT("DriftRight", DriftRight)
```

The registry lets a level JSON create it by string name. Per-component details
are in [`docs/engine/components/`](./docs/engine/components/).

---

## Repository Structure

```
aurora/sdk/                # Aurora core (C++20, namespace aurora)
  clock/                   # Clock + Time
  math/                    # Vec2, Affine2D
  game_objects/            # GameObject
  components/              # Component base, Transform/RectTransform, Body2D,
                           #   SpriteRender, TextRender, Colliders, UIFlat,
                           #   CustomBehaviour, ComponentRegistry
  scene/                   # Scene + SceneManager
  runtime/                 # Runtime (main loop)
  world/                   # World singleton, EventBus, EventRegistry
  systems/render/          # IRenderer, RenderSystem, SDLRenderer
  systems/input/           # IInput, SDLInput, Key
  systems/physics/         # BasicPhysicsSystem
  data/                    # ResourcesManager
  scripting/               # PythonEngine, PythonBindings, ScriptBehaviour
  utils/                   # json_handler

examples/brick_breakers/   # sample game built on Aurora
docs/architecture/         # ARCHITECTURE.md (system skeleton)
docs/engine/               # engine reference: components, systems, features, scripting
main.py                    # CMake wrapper (--build / --run)
CMakeLists.txt             # core + sample game target
```

---

  system skeleton: layers, ownership, startup sequence, frame loop, dependency
  rules.
- [`docs/engine/components/`](./docs/engine/components/) — `Component`,
  `Transform`, `Body2D`, `SpriteRender`, colliders, `CustomBehaviour`,
  `ComponentRegistry`.
- [`docs/engine/systems/`](./docs/engine/systems/) —
  `IRenderer`/`SDLRenderer`/`RenderSystem`, `IInput`/`SDLInput`,
  `BasicPhysicsSystem`.
- [`docs/engine/features/`](./docs/engine/features/) — `Clock & Time`,
  `EventBus`, `GameObject`, `Runtime`, `Scene`, `World`.
- [`docs/engine/scripting/python-bindings-api.md`](./docs/engine/scripting/python-bindings-api.md) —
  Python API exposed by Aurora.

---

## Future features

These are planned for **Yndra**, the project built on the Aurora core. They are
not implemented in this repository yet.

1. **Full native editor (Windows first) in C++** — scene hierarchy, inspector,
   viewport, and the ability to link VS Code so code can be edited from there.
2. **Project export (cook) with `.pack` files** — a bundled archive to protect
   assets and game code.
3. **Android export** — the ability to export games to run on Android devices.
4. **Third-party framework support** — the ability to accept external
   frameworks.

---

## License

The engine and editor code are licensed under the **Mozilla Public License 2.0
(MPL-2.0)**. See the [`LICENSE.md`](./LICENSE.md) file for the full license text.

MPL-2.0 is chosen as a balance between openness and real-world usability:

- **Commercial use is encouraged.** Games built with the engine may keep their
  own code closed.
- **The core stays open.** Improvements to the engine's own source files must
  remain open under MPL-2.0.
- **File-level copyleft.** MPL-2.0 applies per source file, so the engine stays
  open without affecting the user's game code.

---

## Dependencies

Aurora is written in **C++20** with an **embedded Python** scripting layer and






- **nlohmann_json** — JSON parsing for project, level and prefab files.
- **pybind11** — exposes engine types to Python; fetched by CMake.
- *(to be filled in: list each bundled dependency and its license, e.g. SDL2 —
  zlib license, Python embedded runtime — PSF license)*

The `IRenderer` / `IInput` interfaces are reserved so the backend could be
migrated in the future without affecting game code.