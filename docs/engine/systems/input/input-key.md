# Key (Engine Key Enum)

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [Key::Unknown](#41-keyunknown)
   - [Key::Left / Right / Up / Down](#42-keyleft--right--up--down)
   - [Key::A … Key::Z](#43-key-a--key-z)
   - [Key::Num0 … Key::Num9](#44-key-num0--key-num9)
   - [Key::F1 … Key::F24](#45-key-f1--key-f24)
   - [Key::Escape / Tab / CapsLock / Backspace / Enter / NumpadEnter / Space](#46-key-escape--tab--capslock--backspace--enter--numpadenter--space)
   - [Extending the enum](#47-extending-the-enum)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`Key` is an engine-owned `enum class` that lists every keyboard key the engine
understands, identified by a **stable engine name** (`Key::Left`, `Key::Space`,
`Key::A`, …). It is the only key type game code ever sees.

It lives in `aurora/sdk/systems/input/key.h` and is declared inside the `aurora`
namespace.

## 2. Purpose

`Key` exists to keep the engine and game code **backend-agnostic**:

- Game code (`Player`, `PaddleMotor`, …) should **never** include an SDL header
  or reference `SDL_Scancode`.
- Only the concrete backend (`SDLInput`) knows how to translate a real SDL key
  into one of these values.
- Because the values are engine-owned, swapping SDL for another backend (e.g.
  GLFW) does not change a single line of game code.

`Unknown = 0` is the first value on purpose: it is the safe "no key / untracked"
sentinel, so index-based backends can guard against it.

## 3. How to use it

Use `Key` values when calling `IInput::isKeyDown(Key)` (typically through the
`input()` helper inside a `CustomBehaviour`). The backend produces these values
for you; you only consume them.

### Example: moving left/right with the arrow keys

```cpp
#include "components/behaviour/custom_behaviour.h"
#include "components/transform/transform.h"
#include "systems/input/IInput.h"
#include "systems/input/key.h"

class PaddleMotor : public aurora::CustomBehaviour {
public:
    using CustomBehaviour::CustomBehaviour;

    void onUpdate(float dt) override {
        aurora::IInput* in = input();
        if (in == nullptr) return;

        aurora::Transform* t = transform();
        if (t == nullptr) return;

        float dir = 0.0f;
        if (in->isKeyDown(aurora::Key::Left))  dir -= 1.0f;
        if (in->isKeyDown(aurora::Key::Right)) dir += 1.0f;

        t->setX(t->getX() + dir * speed_ * dt);
    }

private:
    float speed_ = 400.0f;
};
```

## 4. API Reference

The enum is a plain list of values, so each entry below shows its identifier and
how it is used in a query. The keys fall into five groups.

### 4.1 `Key::Unknown`

The `0` sentinel meaning "no key / a key the engine does not track". The backend
maps any unmapped physical key to it, and `isKeyDown(Key::Unknown)` always
returns `false`.

**Example:**

```cpp
// Safe pattern: treat Unknown as "nothing pressed".
if (input->isKeyDown(aurora::Key::Unknown)) {
    // never true
}
```

### 4.2 `Key::Left` / `Key::Right` / `Key::Up` / `Key::Down`

The four arrow keys. The most common choice for movement.

**Example:**

```cpp
if (input->isKeyDown(aurora::Key::Up)) {
    // move up
}
```

### 4.3 `Key::A` … `Key::Z`

The 26 letter keys, as `Key::A`, `Key::B`, … `Key::Z`. Useful for WASD-style
controls and shortcuts.

**Example:**

```cpp
// WASD movement using letter keys.
float x = 0.0f, y = 0.0f;
if (input->isKeyDown(aurora::Key::A)) x -= 1.0f;
if (input->isKeyDown(aurora::Key::D)) x += 1.0f;
if (input->isKeyDown(aurora::Key::W)) y -= 1.0f;  // Y-down: W moves up
if (input->isKeyDown(aurora::Key::S)) y += 1.0f;
```

### 4.4 `Key::Num0` … `Key::Num9`

The ten number keys on the top row, exposed as `Key::Num0` … `Key::Num9`
(named `Num*` rather than `0`–`9` to avoid invalid identifiers).

**Example:**

```cpp
// Number keys often used for quick-select slots.
if (input->isKeyDown(aurora::Key::Num1)) {
    // select slot 1
}
```

### 4.5 `Key::F1` … `Key::F24`

The function keys, `Key::F1` through `Key::F24`.

**Example:**

```cpp
// A classic "toggle debug" shortcut.
if (input->isKeyDown(aurora::Key::F1)) {
    // toggle debug overlay
}
```

### 4.6 `Key::Escape` / `Tab` / `CapsLock` / `Backspace` / `Enter` / `NumpadEnter` / `Space`

The system and control keys. Note `Enter` (main Return) and `NumpadEnter` (the
numeric keypad Enter) are **distinct** values. `Space` is the usual jump/confirm
key.

**Example:**

```cpp
if (input->isKeyDown(aurora::Key::Escape)) {
    // request pause / quit
}
if (input->isKeyDown(aurora::Key::Space)) {
    // jump / confirm
}
```

### 4.7 Extending the enum

To support a new key, add a new enumerator **at the end** of the enum (before or
after the existing groups, but keep `Unknown = 0` first), then map the physical
key to it inside `SDLInput::toEngineKey`. Only the backend needs to change.

**Example:**

```cpp
// In key.h, add to the enum:
enum class Key {
    Unknown = 0,
    // ... existing keys ...
    Minus,     // new key: '-' on the top row
};

// In SDLInput.cpp, map it in toEngineKey:
// case SDL_SCANCODE_MINUS: return Key::Minus;
```

## 5. Notes and edge cases

- **Engine-owned, not SDL.** `Key` intentionally does **not** mirror
  `SDL_Scancode`. The backend does the translation; game code stays portable.
- **`Unknown = 0` is intentional.** Backends that index by the underlying int
  (`keys_[static_cast<size_t>(key)]`) rely on `Unknown` being a valid, always-up
  slot that queries guard against.
- **`Enter` vs `NumpadEnter` are separate.** Do not assume one implies the other.
- **Layout-independence.** The backend maps **physical positions**
  (scancodes), not character keycodes, so "the key on the left" means the same
  thing regardless of keyboard language. Letters are therefore positions, not
  typed characters.
- **Append, don't reorder.** Adding new enumerators is safe; reordering existing
  ones would change their integer values and could break any code that relies on
  the backend's array indexing.