# GameObject (Entity Container)

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [GameObject(int id, std::string name)](#41-gameobjectint-id-stdstring-name)
   - [~GameObject()](#42-gameobject)
   - [int getId() const](#43-int-getid-const)
   - [const std::string& getName() const](#44-const-stdstring-getname-const)
   - [void setInput(IInput* input)](#45-void-setinputiinput-input)
   - [IInput* getInput() const](#46-iinput-getinput-const)
   - [T* addComponent<T>(Args&&... args)](#47-t-addcomponenttargs-args)
   - [Component* addComponent(const std::string& name)](#48-component-addcomponentconst-stdstring-name)
   - [T* getComponent<T>() const](#49-t-getcomponentt-const)
   - [T* findComponent<T>() const](#410-t-findcomponentt-const)
   - [void update(float dt)](#411-void-updatefloat-dt)
   - [void fixedUpdate(float fixedDt)](#412-void-fixedupdatefloat-fixeddt)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`GameObject` is **an entity in the game-object + component architecture**. It is
a plain container: it owns a set of components and holds **no game logic** of its
own. All behavior and appearance come entirely from the components attached to
it. Every `GameObject` gets its identity (`id` + `name`) from the owner that
creates it (the `Scene`), never from itself.

It lives in `aurora/sdk/game_objects/game_object.h` / `.cpp` and is declared as
`class aurora::GameObject`.

## 2. Purpose

`GameObject` fulfills a single, focused role: **owning and dispatching to
components**.

- **One component per type is enforced structurally.** Components are stored in
  an `std::unordered_map` keyed by `std::type_index(typeid(T))`, so a given
  component type can appear at most once per `GameObject`. Custom components of
  different types coexist freely; duplicates of the *same* type are impossible by
  design.
- **O(1) exact-type lookups without `dynamic_cast`.** Because the key already
  guarantees the concrete type stored under it, `getComponent<T>()` can use a
  cheap `static_cast`.
- **Ownership is unambiguous.** The `GameObject` owns its components through
  `std::unique_ptr<Component>`. It is non-copyable (a unique owner) and movable
  (ownership of the whole entity can be transferred).
- **It drives the component lifecycle.** It iterates the map once per frame
  (`update` / `fixedUpdate`) and calls the matching virtual hook on each
  component, so it never needs to know concrete component types.
- **It borrows a non-owning `IInput`** so components can read input without the
  engine knowing which concrete behavior needs it.

## 3. How to use it

The `Scene` creates `GameObject`s and assigns them their `id` / `name`. Game code
attaches components and reads them back. Gameplay logic lives *inside* the
components, not on the `GameObject`.

### Example: assembling and driving an entity

```cpp
#include "game_objects/game_object.h"

// The Scene creates the entity and injects the input system (borrowed).
aurora::GameObject ball(/*id=*/1, "ball");
ball.setInput(&input);

// Attach components: the GameObject constructs them and takes ownership.
ball.addComponent<aurora::Transform>(100.0f, 120.0f);
auto* motor = ball.addComponent<aurora::BallMotor>(5.0f); // returns a non-owning T*

// Read a component back (returns nullptr if absent).
if (auto* transform = ball.getComponent<aurora::Transform>()) {
    transform->x += 1.0f;
}

// Per-frame dispatch (called by the engine/Scene).
ball.fixedUpdate(fixedDt); // physics step -> onFixedUpdate on each component
ball.update(dt);           // frame step   -> onUpdate on each component
```

## 4. API Reference

### 4.1 `GameObject(int id, std::string name)`

Constructs an entity with an owner-provided identity. `name` is taken **by
value** and then moved into the member, letting the caller decide whether to copy
or move in while avoiding an extra copy internally.

**Example:**

```cpp
aurora::GameObject paddle(7, "paddle");
```

### 4.2 `~GameObject()`

Destroys the entity and all its owned components. Defined in the `.cpp` (not
`= default` in the header) because that is where `Component` is fully known,
letting `unique_ptr<Component>` invoke the **correct derived destructor** for
each stored component.

**Example:**

```cpp
// Automatic: when the GameObject goes out of scope or its Scene is destroyed,
// every component is destroyed through its concrete type.
```

### 4.3 `int getId() const`

Returns the entity's unique identifier, assigned by the owner (`Scene`) at
creation.

**Example:**

```cpp
const int id = ball.getId(); // scene-assigned identity
```

### 4.4 `const std::string& getName() const`

Returns the entity's name **by const reference** to avoid copying the string on
every call. Do **not** store this reference beyond the `GameObject`'s lifetime.

**Example:**

```cpp
const std::string& name = ball.getName(); // borrowed view, do not retain
```

### 4.5 `void setInput(IInput* input)`

Injection point. The `Scene` calls this right after creating the object so that
every component can later read input — without the engine knowing which concrete
behavior needs it. `IInput` is only forward-declared here (a pointer is stored),
so the full definition is not needed in this header.

**Example:**

```cpp
ball.setInput(&input); // borrow the engine-owned input system
```

### 4.6 `IInput* getInput() const`

Returns the injected `IInput*`, or `nullptr` if no input was injected (e.g. an
object built manually outside a `Scene`). **Callers must null-check.**

**Example:**

```cpp
if (auto* in = owner()->getInput()) {
    if (in->isKeyPressed(aurora::Key::Left)) { /* move left */ }
}
```

### 4.7 `T* addComponent<T>(Args&&... args)`

Creates a component **internally** of concrete type `T`, forwarding `args...` to
its constructor. The caller only names the type `T` (in the angle brackets) and
the constructor arguments; the `GameObject` allocates, owns, and initializes it.

Behavior:

1. Builds the component with `std::make_unique<T>(this, std::forward<Args>(args)...)`.
   `<this>` is passed as the owning `GameObject*`, so the component is created
   already knowing who owns it.
2. Grabs a raw observer pointer **before** moving ownership away.
3. Stores it **upcast to `Component`** under the key `std::type_index(typeid(T))`,
   guaranteeing **one component per type** (replacing any existing same-type one).
4. Calls `onInit()` **exactly once**, *after* storage — so if `onInit()` looks up
   sibling components via `getComponent<>()`, they are already present.
5. Returns a **raw, non-owning `T*`** so the caller can configure the component
   right after creation. Ownership stays inside the `GameObject`.

A template method, so its body **must live in the header**.

**Example:**

```cpp
// GameObject does `new BallMotor(this, 5.0f)` and returns a BallMotor*.
auto* motor = ball.addComponent<BallMotor>(5.0f);
motor->speed = 3.0f; // configure via the returned non-owning pointer
```

### 4.8 `Component* addComponent(const std::string& name)`

Runtime version of `addComponent<T>()`. Looks the component up **by name** in the
global `ComponentRegistry` and adopts a fresh instance, so game code (or a future
JSON loader) can create components without the concrete type being visible in the
caller's translation unit.

Behavior:

- Asks `ComponentRegistry::instance().create(name, this)` for an instance; the
  registry injects `this` as owner, mirroring the template contract.
- If `name` is **not registered**, logs an error to `stderr` and returns
  `nullptr` (nothing is adopted).
- Keys the component by its **concrete type** (`typeid(*raw)`), exactly like the
  template overload, so the one-component-per-type rule holds regardless of how
  it was created.
- Calls `onInit()` **exactly once**, after storage.
- Returns a raw **non-owning** pointer (or `nullptr`).

Defined in the `.cpp` because it needs the full `Component` type and the registry.

**Example:**

```cpp
if (auto* c = obj->addComponent("BallMotor")) {
    // created from the registry by name; obj owns it
} else {
    // unknown component name; an error was logged
}
```

### 4.9 `T* getComponent<T>() const`

Looks up a component by its **exact concrete type**. Returns `nullptr` if absent
(the C++ equivalent of `Optional[T]` / `None`). Uses `static_cast` (cheaper than
`dynamic_cast`) because the map key already guarantees the stored base pointer
really is a `T`.

**Example:**

```cpp
auto* m = ball.getComponent<BallMotor>(); // BallMotor* or nullptr
if (m) { m->speed = 3.0f; }
```

### 4.10 `T* findComponent<T>() const`

Like `getComponent<T>()`, but matches `T` **and any subclass of `T`**, using
`dynamic_cast` over every stored component (a linear scan).

Why it exists: `getComponent<T>()` uses an exact-type key, so it returns
`nullptr` when the stored component is a **subclass** of `T` (e.g.
`PaddleCollider` is stored as `typeid(PaddleCollider)`, and
`getComponent<BoxCollider>()` will not find it). `findComponent<BoxCollider>()`
**will** return a `PaddleCollider` because `dynamic_cast` respects inheritance.

Cost: `O(number of components)`, each a `dynamic_cast`. Acceptable for this
engine's small scenes and once-per-fixed-step collider lookups. Prefer the
exact-type `getComponent<T>()` when subtype matching is not needed.

**Example:**

```cpp
// Returns PaddleCollider* (as BoxCollider*) if any Box subclass exists.
auto* box = obj->findComponent<aurora::BoxCollider>();
```

### 4.11 `void update(float dt)`

Advances every component by one frame. Because the `GameObject` owns the
component map, it is the only place that iterates it (one pass, no lookups).
Uses **virtual dispatch** (`onUpdate(dt)`) so it never needs to know concrete
component types (`no instanceof / dynamic_cast`).

**Example:**

```cpp
ball.update(dt); // each component's onUpdate(dt) runs
```

### 4.12 `void fixedUpdate(float fixedDt)`

Advances every component by one **fixed** step, dispatching `onFixedUpdate(fixedDt)`
via virtual calls. Intended for stepped logic such as physics, separate from the
variable per-frame `update`.

**Example:**

```cpp
ball.fixedUpdate(fixedDt); // each component's onFixedUpdate(fixedDt) runs
```

## 5. Notes and edge cases

- **No game logic here.** `GameObject` is a container only. Behavior and
  appearance live entirely in components; adding logic to the entity itself
  breaks the architecture.
- **One component per type is structural, not checked.** Both `addComponent`
  overloads key by the concrete type, so adding a second component of the same
  type **replaces** the first — duplicates are impossible by design.
- **`getComponent<T>()` vs `findComponent<T>()`.**
  - `getComponent<T>()` = **exact type only** (fast, `static_cast`).
  - `findComponent<T>()` = **type + subclasses** (linear, `dynamic_cast`).
  Use `findComponent` when a base type must match a derived component (e.g.
  colliders); otherwise prefer `getComponent`.
- **`onInit()` runs exactly once, after storage.** This ordering lets `onInit()`
  safely look up sibling components via `getComponent<>()`. Do not call
  `onInit()` again manually.
- **Returned pointers are non-owning.** Both `addComponent` overloads return raw
  pointers that the caller must **not** free; the `GameObject` owns the
  components via `unique_ptr`. The same applies to pointers from
  `getComponent` / `findComponent` — valid only while the component is attached.
- **`getName()` returns a reference.** Do not retain the reference beyond the
  `GameObject`'s lifetime (moving/assigning the entity can invalidate it).
- **`getInput()` may be `nullptr`.** Objects built manually outside a `Scene`
  have no injected input — always null-check before use.
- **Non-copyable, movable.** Copy is deleted (a unique owner); move transfers the
  whole entity, including its components.
- **Runtime creation is name-based.** `addComponent(const std::string&)` depends
  on `ComponentRegistry`; an unregistered name logs to `stderr` and returns
  `nullptr` rather than throwing.