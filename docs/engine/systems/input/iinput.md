# IInput (Abstract Input Interface)

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [virtual bool isKeyDown(Key key) const = 0](#41-virtual-bool-iskeydownkey-key-const--0)
   - [virtual void onKeyDown(Key key) = 0](#42-virtual-void-onkeydownkey-key--0)
   - [virtual void onKeyUp(Key key) = 0](#43-virtual-void-onkeyupkey-key--0)
   - [virtual void handleSDLEvent(const SDL_Event& event) = 0](#44-virtual-void-handlesdleventconst-sdl_event-event--0)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`IInput` is the **abstract input interface** the engine depends on. It defines
the contract for reading key state and for feeding raw backend events into the
input system. It follows the same philosophy as `IRenderer`: the engine only
depends on this contract, never on SDL, so a different backend (e.g. GLFW) could
implement it without touching game code.

It lives in `aurora/sdk/systems/input/IInput.h` and is declared inside the
`aurora` namespace.

## 2. Purpose

`IInput` separates **passive state queries** (what game logic calls every frame)
from **event intake** (what the event pump calls once per frame):

- **State query:** `isKeyDown(Key)` — an O(1) "is this key currently held?"
  read that gameplay code uses every frame.
- **Event intake:** `onKeyDown` / `onKeyUp` / `handleSDLEvent` — update the
  stored state by translating raw backend events into engine `Key` values.

Keeping these roles separate means:
- Game code only ever touches `isKeyDown`; it never processes events.
- The single event pump (in the renderer backend) is the only caller of the
  intake methods, so key-state bookkeeping lives in exactly one place.

`IInput` intentionally does **not** include SDL headers. The raw event type is a
forward-declared `SDL_Event`, so the interface stays backend-agnostic and only
concrete implementations include `<SDL2/SDL.h>`.

## 3. How to use it

Game code receives an `IInput*` (usually via the `input()` helper on
`CustomBehaviour`) and calls `isKeyDown`. The **event intake** methods are called
by the backend's event pump — you normally do not call them yourself.

The forward-declared `SDL_Event` means: include `IInput.h` freely in game code;
you only need SDL headers if you are implementing the interface (e.g.
`SDLInput.cpp`).

### Example: querying state from gameplay code

```cpp
#include "components/behaviour/custom_behaviour.h"
#include "components/transform/transform.h"
#include "systems/input/IInput.h"
#include "systems/input/key.h"

class Jump : public aurora::CustomBehaviour {
public:
    using CustomBehaviour::CustomBehaviour;

    void onUpdate(float /*dt*/) override {
        // Always null-check: input() is nullptr outside a Scene.
        if (aurora::IInput* in = input()) {
            if (in->isKeyDown(aurora::Key::Space) && isGrounded_) {
                // trigger a jump here
            }
        }
    }

private:
    bool isGrounded_ = true;
};
```

## 4. API Reference

### 4.1 `virtual bool isKeyDown(Key key) const = 0`

Returns `true` while the given physical key is **held down**, `false` otherwise.
This is the O(1) query that gameplay code calls every frame. The concrete
implementation is a single array read indexed by the `Key`'s integer value.

**Example:**

```cpp
// Continuous (held) input: keep moving while the key is down.
if (input->isKeyDown(aurora::Key::Right)) {
    moveRight();
}
```

### 4.2 `virtual void onKeyDown(Key key) = 0`

Event-intake hook: notifies the input system that `key` **began being held**. The
concrete input sets the "pressed" state for that key. Called by the event pump,
not by game code.

**Example:**

```cpp
// Conceptual: the backend calls this when it sees a key press.
inputImpl.onKeyDown(aurora::Key::Space);
```

### 4.3 `virtual void onKeyUp(Key key) = 0`

Event-intake hook: notifies the input system that `key` was **released**. The
concrete input clears the pressed state for that key. Called by the event pump,
not by game code.

**Example:**

```cpp
// Conceptual: the backend calls this when it sees a key release.
inputImpl.onKeyUp(aurora::Key::Space);
```

### 4.4 `virtual void handleSDLEvent(const SDL_Event& event) = 0`

Processes **one raw backend event** (e.g. an SDL `KEYDOWN` / `KEYUP`) and updates
the key state accordingly. The parameter is a reference to the **forward-declared**
`SDL_Event`, so only implementations that include `<SDL2/SDL.h>` see its fields.

The engine's single event pump calls this for every SDL event once per frame.

**Example:**

```cpp
// Inside the renderer/backend event loop (conceptual):
// SDL_Event e;
// while (SDL_PollEvent(&e)) { input.handleSDLEvent(e); }
```

### 4.5 Implementing a custom backend

To add a new input backend, derive from `IInput` and implement all four methods.
This is what keeps the engine portable: a GLFW backend would implement the same
contract without touching game code.

**Example:**

```cpp
class MyInput final : public aurora::IInput {
public:
    bool isKeyDown(aurora::Key key) const override {
        return key == aurora::Key::Unknown ? false : down_[static_cast<size_t>(key)];
    }
    void onKeyDown(aurora::Key key) override {
        if (key != aurora::Key::Unknown) down_[static_cast<size_t>(key)] = true;
    }
    void onKeyUp(aurora::Key key) override {
        if (key != aurora::Key::Unknown) down_[static_cast<size_t>(key)] = false;
    }
    void handleSDLEvent(const SDL_Event& event) override {
        // translate event -> onKeyDown/onKeyUp
    }
private:
    bool down_[static_cast<size_t>(aurora::Key::Down) + 1] = { false };
};
```

## 5. Notes and edge cases

- **Two roles, two callers.** `isKeyDown` is for game logic (every frame);
  `onKeyDown`/`onKeyUp`/`handleSDLEvent` are for the single event pump (once per
  frame). Do not call the intake methods from gameplay code.
- **No SDL in game code.** `SDL_Event` is forward-declared, so game code can
  include `IInput.h` without pulling in SDL. Only backend `.cpp`/`.h` files that
  actually touch the event need `<SDL2/SDL.h>`.
- **Always null-check the pointer.** `CustomBehaviour::input()` returns `nullptr`
  when the object was built outside a `Scene` or no input was injected. Guard
  before calling.
- **Virtual destructor.** `~IInput()` is virtual, so implementations can be
  deleted safely through an `IInput*`.
- **State, not edges.** `isKeyDown` reports whether a key *is currently held*; it
  does not tell you if it was pressed *this frame*. If a game needs
  "just pressed this frame", track the previous frame's state in the game code
  (or extend the backend) rather than changing this contract.