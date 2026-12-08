# ComponentRegistry

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [using Factory](#41-using-factory)
   - [static ComponentRegistry& instance()](#42-static-componentregistry-instance)
   - [void registerFactory(const std::string& name, Factory factory)](#43-void-registerfactoryconst-stdstring-name-factory-factory)
   - [std::unique_ptr<Component> create(const std::string& name, GameObject* owner) const](#44-stdunique_ptrcomponent-createstdstring-name-gameobject-owner-const)
   - [bool has(const std::string& name) const](#45-bool-hasconst-stdstring-name-const)
   - [std::vector<std::string> getRegisteredNames() const](#46-stdvectorstring-getregisterednames-const)
   - [AURORA_REGISTER_COMPONENT(name, type) macro](#47-aurora_register_componentname-type-macro)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`ComponentRegistry` is a **name-to-factory map** that allows components to be
created **by string at runtime** (for example, from JSON level files) instead of
by concrete type at compile time. It is a process-wide **singleton**.

It lives in `aurora/sdk/components/registry/component_registry.h` and is declared
inside the `aurora` namespace.

## 2. Purpose

`ComponentRegistry` is the mechanism that lets **game code self-register**: the
developer drops a `.cpp` in `examples/<game>/code/`, adds **one** macro line, and
never has to touch `main.cpp` or the `Runtime`. `build.py` already compiles every
`.cpp` under that folder, so the registration runs automatically before `main()`.

Key design choices:

- **Function-local singleton** avoids the classic "static initialization order
  fiasco": every call to `instance()` returns a fully-constructed registry, no
  matter who calls it first.
- **Factory signature matches `GameObject::addComponent<T>()`**: the owner
  `GameObject*` is **always injected by the caller** (the GameObject itself),
  never passed from game code.
- **Duplicate names are rejected** (the first registration is kept) with a
  one-time warning, rather than silently overriding, since duplicate names across
  files are almost always a copy/paste mistake.

## 3. How to use it

Register your component once (usually via the `AURORA_REGISTER_COMPONENT` macro),
then create instances **by string name** — directly in code or from level data
loaded by the `Runtime`/`Scene`.

### Example: register a behavior and create it by name

```cpp
// PaddleMotor.cpp (compiled by build.py):
#include "components/registry/component_registry.h"
#include "components/behaviour/custom_behaviour.h"

class PaddleMotor : public aurora::CustomBehaviour {
public:
    using CustomBehaviour::CustomBehaviour;
    // ... override hooks ...
};

// Self-register at program startup (before main()). The semicolon is optional.
AURORA_REGISTER_COMPONENT("PaddleMotor", PaddleMotor)
```

```cpp
// Elsewhere (e.g. a level loader): create the component by its string name.
aurora::GameObject* entity = scene->createGameObject("Player");

auto comp = aurora::ComponentRegistry::instance().create("PaddleMotor", entity);
if (comp) {
    // The registry returns an owning unique_ptr; hand it to the GameObject.
    // (Use the GameObject API you have available to adopt the existing component.)
}
```

## 4. API Reference

### 4.1 `using Factory`

The function type used to build a fresh component bound to an owner:
`std::function<std::unique_ptr<Component>(GameObject* owner)>`. A factory returns
`nullptr` (an empty `unique_ptr`) when it cannot create the component.

**Example:**

```cpp
aurora::ComponentRegistry::Factory makeHealth =
    [](aurora::GameObject* owner) -> std::unique_ptr<aurora::Component> {
        return std::make_unique<Health>(owner);
    };
```

### 4.2 `static ComponentRegistry& instance()`

Returns the one global registry. Implemented with a function-local `static`, so it
is created on first use and thread-safe in C++11+.

**Example:**

```cpp
aurora::ComponentRegistry& reg = aurora::ComponentRegistry::instance();
```

### 4.3 `void registerFactory(const std::string& name, Factory factory)`

Registers `factory` under `name`. If `name` is already taken, the **existing
factory is kept** and a warning is printed once to `stderr` (safer than a silent
override that could hide duplicate names across files).

**Example:**

```cpp
aurora::ComponentRegistry::instance().registerFactory(
    "Health",
    [](aurora::GameObject* owner) -> std::unique_ptr<aurora::Component> {
        return std::make_unique<Health>(owner);
    });
```

### 4.4 `std::unique_ptr<Component> create(const std::string& name, GameObject* owner) const`

Creates the component registered under `name`, or returns `nullptr` if the name is
absent. The caller owns the returned `unique_ptr` (typically moved into a
`GameObject`). The `owner` is injected into the component's constructor by the
factory.

**Example:**

```cpp
auto comp = aurora::ComponentRegistry::instance().create("Health", entity);
if (comp != nullptr) {
    // Adopt 'comp' into 'entity' (the caller owns the returned unique_ptr).
} else {
    // Unknown name: decide how to react (log, skip, use a default).
}
```

### 4.5 `bool has(const std::string& name) const`

Returns `true` if a factory is registered under `name`. Use it to validate names
before creating, so typos fail gracefully.

**Example:**

```cpp
if (aurora::ComponentRegistry::instance().has("Health")) {
    auto hp = aurora::ComponentRegistry::instance().create("Health", entity);
    // ... adopt hp ...
}
```

### 4.6 `std::vector<std::string> getRegisteredNames() const`

Returns all registered component names. Useful for debugging, editor listings, or
validating that every component referenced by a level file exists.

**Example:**

```cpp
for (const std::string& name :
     aurora::ComponentRegistry::instance().getRegisteredNames()) {
    // e.g. print or log the available components
}
```

### 4.7 `AURORA_REGISTER_COMPONENT(name, type)` macro

Self-registers `type` in the global registry under the string `name`. It expands
into a file-scope `static` object whose constructor registers the factory at
program startup (before `main()`). Place it at the **bottom of the component's
`.cpp`**.

**Example:**

```cpp
// Bottom of PaddleMotor.cpp:
AURORA_REGISTER_COMPONENT("PaddleMotor", PaddleMotor)
```

## 5. Notes and edge cases

- **Link-time requirement.** Because `build.py` passes every `.cpp` directly to
  the compiler/linker, the translation unit is always linked, so the registration
  constructor always runs. If the engine ever switches to per-module static `.a`
  libraries, those modules must be linked with `--whole-archive` or an explicit
  "anchor" reference to keep the registration alive.
- **First registration wins.** Duplicate names log a warning to `stderr` and keep
  the first factory. Two files registering the same name is almost always a
  copy/paste bug.
- **Owner is always injected.** Never pass an owner from game code; the macro's
  factory receives it from the caller (`addComponent(name)` / `create(name, owner)`).
- **No copy / no move.** It is a process-wide singleton; copy construction and
  assignment are deleted.
- **Creation is stringly-typed.** When loading component names from external data,
  validate them (e.g. with `has`) so unknown names fail gracefully instead of
  silently producing `nullptr`.
- **Registry returns ownership.** `create()` returns an owning `unique_ptr`; the
  caller (typically the `GameObject`) takes responsibility for it.