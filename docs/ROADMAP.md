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

- [ ] **`index`** — regenerates `scripts_index.json` / `prefabs_index.json`
      without starting the game. Today the engine regenerates them on every
      `run()`; having it as a command avoids launching the game just to refresh
      the index.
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