# Python Scripting API (`aurora` module)

> How to call the engine from a Python script.
> The module is defined in `aurora/sdk/scripting/python_bindings.cpp` via
> `PYBIND11_EMBEDDED_MODULE(aurora, ...)`. This document is the reference for
> every symbol it exposes.

---

## Index

1. [How the module works](#1-how-the-module-works)
2. [The script contract](#2-the-script-contract)
3. [API Reference](#3-api-reference)
   - [Module-level singletons](#31-module-level-singletons)
   - [`Key` enum](#32-key-enum)
   - [`IInput`](#33-iinput)
   - [`SceneManager`](#34-scenemanager)
   - [`World`](#35-world)
   - [`Scene`](#36-scene)
   - [`GameObject`](#37-gameobject)
   - [`Component`](#38-component)
   - [`Transform`](#39-transform)
   - [`Body2D`](#310-body2d)
   - [`BoxCollider`](#311-boxcollider)
   - [`CircleCollider`](#312-circlecollider)
   - [`CustomBehaviour`](#313-custombehaviour)
   - [`EventBus`](#314-eventbus)
4. [Using the EventBus from Python](#4-using-the-eventbus-from-python)
5. [Porting C++ gameplay code to Python](#5-porting-c-gameplay-code-to-python)
6. [Gotchas](#6-gotchas)

---

## 1. How the module works

`python_bindings.h` is **empty on purpose**. There is nothing to call from C++:
the pybind11 embedded-module macro registers the `aurora` module at
static-init time, and it becomes importable as soon as the embedded interpreter
starts (`PythonEngine::init()` inside the runtime).

```python
import aurora   # no setup needed
```

**Why the header has no code:** including `python_bindings.h` is not required
to register the bindings. The bindings exist because `python_bindings.cpp` is
part of the target. The header only documents the integration point.

**Scripts directory:** `PythonEngine::init()` appends the scripts directory to
`sys.path`, so a script inside `assets/scripts/` can simply `import aurora` and
be imported by the engine with a plain `import <ScriptName>`.

---

## 2. The script contract

The engine connects a Python script to an entity through a `ScriptBehaviour`
(C++ component). To make a script usable from a level JSON, follow these rules:

| Rule | Detail |
|---|---|
| **File name = class name** | `BallMotor.py` must define `class BallMotor`. The bridge resolves `module.attr(classname)` with the exact same name. |
| **Base class** | Inherit from `aurora.CustomBehaviour`. |
| **No-arg constructor** | The bridge instantiates `ClassName()` with no arguments. Read your data from `self.game_object`. |
| **Owner injection** | The bridge sets `self.game_object = <GameObject>` once, before `on_init`. Do **not** set it yourself. |
| **Hooks are optional** | Define only the hooks you need; missing ones are skipped (near-zero cost). |

### Available hooks (exact names)

```python
class MyScript(aurora.CustomBehaviour):

    def on_init(self):            # once, on creation (before on_enable)
        ...

    def on_enable(self):          # when enabled
        ...

    def on_disable(self):         # when disabled
        ...

    def on_destroy(self):         # once, just before the component is released
        ...

    def on_update(self, dt):      # every rendered frame (dt in seconds)
        ...

    def on_fixed_update(self, fdt):   # every fixed physics step
        ...

    def on_collision_enter(self, other):   # solid collision; `other` is the other GameObject
        ...

    def on_trigger_enter(self, other):     # trigger overlap begins
        ...

    def on_trigger_exit(self, other):      # trigger overlap ends
        ...
```

> **Collision hooks receive a `GameObject`, not a `Component`.**
> On the C++ side the hook passes the collider; the bridge converts it to the
> collider's **owner** before calling Python. So `other` is an `aurora.GameObject`.

### Using a script from a level JSON

Register the script by its **file stem** as the component `type`:

```json
{
  "entity_id": "ball-1",
  "components": [
    { "type": "Transform", "data": { "x": 400.0, "y": 530.0 } },
    { "type": "BallMotor", "data": {} }
  ]
}
```

Every `.py` file in the scripts directory is auto-registered as a component
factory (with `unique = false`, so an entity may hold several scripts).

---

## 3. API Reference

All symbols live in the `aurora` module. Access them as `aurora.<Name>`.

### 3.1 Module-level singletons

Two convenience objects are exposed directly on the module (no `.instance()`
needed):

```python
aurora.world          # World singleton
aurora.event_bus      # EventBus singleton
```

Use them as `aurora.world.get_active_scene()` and
`aurora.event_bus.publish(...)`.

---

### 3.2 `Key` enum

Input key codes. Reference as `aurora.Key.Up`, `aurora.Key.Space`, etc.

| Group | Values |
|---|---|
| Arrows | `Left`, `Right`, `Up`, `Down` |
| Letters | `A` … `Z` |
| Digits | `Num0` … `Num9` |
| Function keys | `F1` … `F24` |
| Special | `Unknown`, `Escape`, `Tab`, `CapsLock`, `Backspace`, `Enter`, `NumpadEnter`, `Space` |

**Example:**

```python
if aurora.world.get_input().is_key_down(aurora.Key.Space):
    ...
```

---

### 3.3 `IInput`

Read-only input query. **Only `is_key_down` is exposed** — the engine's input
pump (key-down/key-up/handle event) is deliberately *not* callable from scripts.

```python
def is_key_down(self, key: aurora.Key) -> bool
```

| Method | Returns | Notes |
|---|---|---|
| `is_key_down(key)` | `bool` | True while the key is held this frame. |

**Example** (from `BallMotor.py`):

```python
inp = aurora.world.get_input()
if inp is not None and inp.is_key_down(aurora.Key.Space):
    # shoot
    ...
```

---

### 3.4 `SceneManager`

Static, namespace-like class (no instances). Scripts call it as
`aurora.SceneManager.<method>`.

| Method | Returns | Notes |
|---|---|---|
| `load_scene(key)` | `bool` | **Records** a replace-load request. Applied by the runtime at a safe point (between frames) — safe to call from a hook. |
| `load_scene_additive(key)` | `bool` | Records an **additive** load (new scene on top of the current one). |
| `has_pending_scene_load()` | `bool` | True if a load has been requested and not yet processed. |

**Example:**

```python
# Reload the current level (safe: only queues the request)
aurora.SceneManager.load_scene("level_1")
```

> **Important:** `load_scene` does **not** destroy the scene immediately. The
> runtime processes it between frames, so calling it from `on_update` or an
> event handler never tears down objects mid-update.

---

### 3.5 `World`

Global service. Access via `aurora.world`.

| Method | Returns | Notes |
|---|---|---|
| `get_active_scene()` | `Scene \| None` | The currently active scene. |
| `find_scene_by_name(name)` | `Scene \| None` | Look up a scene by key (e.g. `"level_1"`). |
| `create_game_object(scene, name, x=0.0, y=0.0)` | `GameObject \| None` | Creates an entity **in the given scene**, with a `Transform` at `(x, y)`. |
| `get_input()` | `IInput \| None` | The input system. May be `None`; guard it. |

**Example:**

```python
scene = aurora.world.find_scene_by_name("level_1")
go = aurora.world.create_game_object(scene, "brick", 150.0, 60.0)
```

---

### 3.6 `Scene`

Obtained from `aurora.world.get_active_scene()` /
`aurora.world.find_scene_by_name(...)`.

| Method | Returns | Notes |
|---|---|---|
| `get_name()` | `str` | Scene name. |
| `find_by_id(id)` | `GameObject \| None` | Look up an entity by its monotonic id. |
| `find_by_name(name)` | `GameObject \| None` | Look up an entity by its name. |
| `create_game_object(name, x=0.0, y=0.0)` | `GameObject \| None` | Create an entity in this scene (a `Transform` is attached). |
| `get_object_count()` | `int` | Number of live entities. |

**Example:**

```python
scene = aurora.world.get_active_scene()
if scene is not None:
    paddle = scene.find_by_name("paddle-1")
```

---

### 3.7 `GameObject`

An entity. Obtained from a `Scene` lookup, the `World` factory, or
`self.game_object` inside a `CustomBehaviour`.

| Method | Returns | Notes |
|---|---|---|
| `get_id()` | `int` | Unique, monotonic id (never reused). |
| `get_name()` | `str` | Entity name (the `entity_id` from the level JSON). |
| `get_transform()` | `Transform \| None` | The entity's `Transform`. |
| `get_body2d()` | `Body2D \| None` | The entity's `Body2D`. |
| `get_box_collider()` | `BoxCollider \| None` | The entity's `BoxCollider`. |
| `get_circle_collider()` | `CircleCollider \| None` | The entity's `CircleCollider`. |
| `add_component(name)` | `Component \| None` | Creates a component by its **registered type name** (same names used in level JSON `"type"`). Configure it afterwards with the component's setters. Returns `None` if the name is unknown. |
```
| `request_destroy()` | `None` | **Requests** deferred destruction. Actually removed by the scene at a safe point (after the update loop). |
| `dont_destroy_on_load()` | `None` | Marks this entity as persistent across scene reloads. Idempotent, no arguments. Once set it cannot be cleared. |
| `is_perpetual()` | `bool` | True if the entity is flagged persistent. |

**Example:**

```python
# Equivalent of a C++ factory (brick_factory.cpp), Unity-style:
brick = aurora.world.create_game_object(scene, "brick", 150.0, 60.0)

sprite = brick.add_component("SpriteRender")
sprite.set_sprite_path("block_blue")
sprite.set_width(66.0)
sprite.set_height(30.0)

col = brick.add_component("BoxCollider")
col.set_width(66.0)
col.set_height(30.0)

brick.add_component("BrickHealthSystem")   # registered in the game library
```

```md
> **Note:** `request_destroy()` is a no-op on a persistent entity. A script that calls `dont_destroy_on_load()` will survive `load_scene()` and its `on_destroy` will NOT run on reload — unsubscribe any EventBus handlers manually if needed.
```

### 3.8 `Component`

Base class of all components. All component types below inherit from it.

| Method | Returns | Notes |
|---|---|---|
| `get_type_name()` | `str` | The registered type name. |
| `get_owner()` | `GameObject` | The entity that owns this component (borrowed reference). |
| `is_enabled()` | `bool` | Whether the component is enabled. |
| `set_enabled(value)` | `None` | Enable / disable the component. |

**Example:**

```python
comp = self.get_box_collider() if hasattr(self, "get_box_collider") else None
# generally reached through a GameObject getter, e.g.:
box = other.get_box_collider()
if box is not None and box.is_enabled():
    ...
```

---

### 3.9 `Transform`

| Method | Returns | Notes |
|---|---|---|
| `get_x()` / `get_y()` | `float` | Position components. |
| `set_x(x)` / `set_y(y)` | `None` | Set one axis. |
| `get_position()` | `(float, float)` | Tuple `(x, y)`. |
| `set_position(x, y)` | `None` | Set both axes. |
| `get_rotation()` / `set_rotation(r)` | `float` / `None` | Rotation (radians). |
| `get_scale()` / `set_scale(s)` | `float` / `None` | Uniform scale. |

**Example** (from `BallMotor.py`):

```python
t = self.game_object.get_transform()
paddle_t = self.paddle.get_transform()
if t is not None and paddle_t is not None:
    t.set_position(paddle_t.get_x(), t.get_y())
```

---

### 3.10 `Body2D`

| Method | Returns | Notes |
|---|---|---|
| `set_velocity(x, y)` | `None` | Set both velocity components. |
| `set_velocity_x(x)` / `set_velocity_y(y)` | `None` | Set one component. |
| `get_velocity_x()` / `get_velocity_y()` | `float` | Read one component. |
| `is_kinematic()` | `bool` | True = physics does **not** integrate this body. |
| `set_is_kinematic(value)` | `None` | Toggle kinematic. |

**Example** (from `BallMotor.py` — attached vs. free):

```python
body = self.game_object.get_body2d()
if body is not None:
    body.set_is_kinematic(True)      # attached: follow the paddle
    body.set_velocity(0.0, 0.0)

# shoot:
body.set_is_kinematic(False)
body.set_velocity(0.0, -600.0)
```

---

### 3.11 `BoxCollider`

AABB geometry (full extents, **not** half-extents). Center = owner's `Transform`.

| Method | Returns | Notes |
|---|---|---|
| `get_width()` | `float` | Full width. |
| `get_height()` | `float` | Full height. |
| `set_width(w)` / `set_height(h)` | `None` | Set one dimension (full extents). |
| `set_size(w, h)` | `None` | Set both dimensions at once. |

**Example** (from `BallMotor.py` bounce math):

```python
box = other.get_box_collider()
if box is not None:
    half_w = box.get_width() * 0.5
```

---

### 3.11.b `SpriteRender`

Draws a sprite centered on the owner's `Transform`. Width/height are the full
extents (same convention as `BoxCollider`).

| Method | Returns | Notes |
|---|---|---|
| `set_sprite_path(key)` / `get_sprite_path()` | `None` / `str` | Logical texture key (e.g. `"block_blue"`). |
| `set_width(w)` / `get_width()` | `None` / `float` | Full width. |
| `set_height(h)` / `get_height()` | `None` / `float` | Full height. |

**Example:**

```python
sprite = go.add_component("SpriteRender")
sprite.set_sprite_path("block_blue")
sprite.set_width(66.0)
sprite.set_height(30.0)
```

---

### 3.12 `CircleCollider`

Center = owner's `Transform`.

| Method | Returns | Notes |
|---|---|---|
| `get_radius()` | `float` | Radius. |

---

### 3.13 `CustomBehaviour`

The base class Python scripts inherit from.

| Member | Type | Notes |
|---|---|---|
| `game_object` | `GameObject` | Injected by the bridge once, before `on_init`. |
| `transform()` | `Transform \| None` | Shortcut to the owner's `Transform`. |

> **Warning:** `self.game_object` is an **attribute**, not a method — write
> `self.game_object.get_name()`, **not** `self.game_object().get_name()`.
> The `transform()` helper *is* a method.

**Example skeleton:**

```python
import aurora

class BallMotor(aurora.CustomBehaviour):

    def on_init(self):
        self.transform = self.game_object.get_transform()
        self.body = self.game_object.get_body2d()

    def on_update(self, dt):
        if self.body is not None:
            self.body.set_is_kinematic(True)

    def on_collision_enter(self, other):
        box = other.get_box_collider()
        if box is not None:
            ...
```

---

### 3.14 `EventBus`

Synchronous, name-keyed publish/subscribe bus. Access via `aurora.event_bus`.

| Method | Returns | Notes |
|---|---|---|
| `subscribe(event_name, callback)` | `int` token | Registers `callback(payload)` for `event_name`. **Keep the token** to unsubscribe. |
| `unsubscribe(event_name, token)` | `None` | Removes the subscription. Safe no-op if already gone. |
| `publish(event_name, payload)` | `None` | Fires every handler for `event_name` immediately, in registration order. `payload` is a `dict`. |

See [section 4](#4-using-the-eventbus-from-python) for full details, payload
rules, and examples.

---

## 4. Using the EventBus from Python

### 4.1 How it works

- The bus is **keyed by event name** (a string), not by a C++ type. C++ and
  Python refer to the same event with the same string id.
- Dispatch is **synchronous and immediate**: `publish` calls every handler right
  away, in registration order. There is **no queue and no `flush()`**.
- The payload travels as JSON internally. The bridge converts:
  - **Python → bus:** `dict`, `list`, `int`, `float`, `bool`, `str`, `None`.
  - **bus → Python:** the same shapes, delivered as a native Python object
    (dict / list / scalar).

### 4.2 Payloads are validated

Every event must be **declared in `config/project.json`** under `game_events`,
with a typed payload schema. Allowed field types: `int`, `float`, `bool`,
`string`, `gameobject`.

```json
"game_events": {
  "BallLostEvent":  { "payload": { "remainingLives": "int" } },
  "BrickHitEvent":  { "payload": { "brick": "gameobject" } },
  "PlayerDiedEvent":{ "payload": {} },
  "GameOver":       { "payload": {} }
}
```

**Rules enforced when you `publish`:**

| Situation | Result |
|---|---|
| Event not declared in `project.json` | **Refused** — logged, not dispatched. |
| Payload is not an object | **Refused**. |
| A declared field is missing | **Refused**. |
| A declared field has the wrong type | **Refused**. |
| An undeclared extra field is present | **Refused**. |
| `subscribe` on an undeclared event | Warning only; still registers. |

A malformed payload never reaches a handler. Watch `stderr` for
`[EventBus] Refused: ...` messages when a publish does not fire.

> **`gameobject` payloads:** a `GameObject` cannot travel by pointer through the
> bus — it goes as its **integer id** (or `None`). On the subscriber side you
> resolve the id back to a `GameObject` with
> `scene.find_by_id(payload["brick"])`.

### 4.3 subscribe / publish / unsubscribe

```python
import aurora

class BrickHitListener(aurora.CustomBehaviour):

    def on_init(self):
        # Keep the token on self so we can unsubscribe later.
        self.token = aurora.event_bus.subscribe("BrickHitEvent", self._on_brick_hit)

    def on_destroy(self):
        # RAII: drop the handler before this script is destroyed,
        # otherwise a stale handler could fire after the object is gone.
        aurora.event_bus.unsubscribe("BrickHitEvent", self.token)

    def _on_brick_hit(self, payload):
        # payload is a dict: { "brick": <int id> }
        brick_id = payload["brick"]
        scene = aurora.world.get_active_scene()
        if scene is not None:
            brick = scene.find_by_id(brick_id)
            # ... react to the brick hit ...
```

**Publishing** (empty payload → empty dict `{}`):

```python
aurora.event_bus.publish("PlayerDiedEvent", {})

# With fields:
aurora.event_bus.publish("BallLostEvent", { "remainingLives": 2 })
aurora.event_bus.publish("BrickHitEvent", { "brick": self.game_object.get_id() })
```

### 4.4 Rules for handlers

| Rule | Why |
|---|---|
| **Always unsubscribe in `on_destroy`.** | A stale handler can fire after the Python object is gone. Store the token on `self`. |
| **Do not destroy entities inside a handler.** | Handlers run inline inside `publish()`. Destroying/mutating collections mid-dispatch is unsafe. Set a **flag** and act on it in `on_update` instead. |
| **Treat the payload as read-only.** | It is shared by all handlers of one dispatch. |
| **A handler subscribed during a dispatch does not receive that event.** | `publish` iterates a snapshot; the new subscription starts on the next publish. |
| **A broken handler does not crash the engine.** | Python errors are logged to `stderr` and other subscribers keep running. |

### 4.5 The "set a flag" pattern (deferred work)

Because the bus is synchronous, work that would restructure the scene must be
deferred to a safe point:

```python
class GameManager(aurora.CustomBehaviour):

    def on_init(self):
        self.reload_pending = False
        self.token = aurora.event_bus.subscribe(
            "PlayerDiedEvent", self._on_player_died)

    def on_destroy(self):
        aurora.event_bus.unsubscribe("PlayerDiedEvent", self.token)

    def _on_player_died(self, payload):
        # Do NOT reload here — just record the intent.
        self.reload_pending = True

    def on_update(self, dt):
        if self.reload_pending:
            self.reload_pending = False
            # Safe point: SceneManager only queues the request anyway.
            aurora.SceneManager.load_scene("level_1")
```

### 4.6 Keeping a subscription alive across a reload

From Python, mark the entity with `dont_destroy_on_load()` inside `on_init`
of the persistent script. The entity survives `load_scene(...)` and so does
its `on_destroy` — meaning the subscription survives too.
---


```python
class ScriptPerpetual(aurora.CustomBehaviour):

    def on_init(self):
        # Flag this entity as persistent BEFORE subscribing.
        self.game_object.dont_destroy_on_load()
        self.token = aurora.event_bus.subscribe(
            "EventName", fn)
```
---

Without `dont_destroy_on_load()`, `load_scene(...)` will destroy the entity
on reload and the EventBus handler will be dropped when its `on_destroy`
runs. There is no way to clear the flag once set (matches C++), so use it
only on genuinely persistent conductors.

---

## 5. Gotchas

- **`self.game_object` is an attribute**, not a method (unlike C++
  `gameObject()`). Do not add `()`.
- **Component getters return `None`** when the component is absent. Guard every
  `get_transform()` / `get_body2d()` / `get_box_collider()` result.
- **`get_input()` and `get_active_scene()` can be `None`.** Guard them.
- **Vector return type:** `get_position()` returns a Python tuple `(x, y)`.
- **Setters return `None`.** Never assign the result of `set_x(...)` /
  `set_position(...)`.
- **`load_scene` is deferred.** It only queues a request; the runtime applies it
  between frames.
- **`request_destroy` is deferred.** The entity is removed at a safe point, not
  immediately — do not keep using the reference after requesting destroy.
- **Payloads must match `project.json`.** A missing field, wrong type, or extra
  field silently refuses the publish (check `stderr`).
- **`gameobject` payload fields are ids**, not objects. Resolve with
  `scene.find_by_id(...)`.
- **Always unsubscribe** in `on_destroy` to avoid stale handlers.
- **Errors are logged, not raised.** A Python error inside a hook or event
  handler is printed to `stderr` and skipped for that frame; it does not stop the
  engine.
- **`dont_destroy_on_load()` cannot be undone.** It mirrors the C++ one-way
  flag (`perpetual_`). Setting it on a normal level entity makes that entity
  survive every subsequent `load_scene(...)`.
- **`request_destroy()` is a no-op on a persistent entity.** If
  `is_perpetual()` is `True`, `request_destroy()` silently does nothing —
  the entity is kept.
- **`add_component(name)` runs `on_init()` / `on_enable()` immediately.** Setting
  properties afterwards is fine (Unity-style), but if a component's hook reads its
  own size, the value you set after the fact is only observed from the next frame.
- **Not every component is in the registry.** `add_component` only succeeds for
  names registered via `AURORA_REGISTER_COMPONENT` (e.g. `"Transform"`,
  `"Body2D"`, `"BoxCollider"`, `"CircleCollider"`, `"SpriteRender"`, and any
  game-specific types). Unknown names return `None` and log to `stderr`.
- **`BrickCollider` is currently a legacy C++ component** (a `BoxCollider` subtype
  that publishes `BrickHitEvent`). For now, port the collision-trigger logic as a
  Python `CustomBehaviour` that subscribes to `BrickHitEvent`. A proper
  prefab/registry-based replacement is the TODO on both `brick_factory.cpp` and
  `python_bindings.cpp`.