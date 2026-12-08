# SDLInput (Concrete SDL Input Backend)

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [SDLInput() / ~SDLInput()](#41-sdlinput--sdlinput)
   - [bool isKeyDown(Key key) const override](#42-bool-iskeydownkey-key-const-override)
   - [void onKeyDown(Key key) override](#43-void-onkeydownkey-key-override)
   - [void onKeyUp(Key key) override](#44-void-onkeyupkey-key-override)
   - [void handleSDLEvent(const SDL_Event& event) override](#45-void-handlesdleventconst-sdl_event-event-override)
   - [static Key toEngineKey(SDL_Scancode scancode)](#46-static-key-toenginekeysdl_scancode-scancode)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`SDLInput` is the **concrete `IInput` backend built on SDL**. It is the only
place (besides `SDLRenderer`) that includes SDL for input. Internally it keeps a
plain boolean array indexed by the engine's `Key` enum, so game code can query
key state in O(1) without ever seeing an SDL type.

It lives in `aurora/sdk/systems/input/SDLInput.h` / `.cpp` and is declared inside
the `aurora` namespace as `class SDLInput final : public IInput`.

## 2. Purpose

`SDLInput` fulfills the `IInput` contract using SDL3-style physical key
positions:

- **Translate** raw SDL events into engine `Key` values via `toEngineKey`.
- **Store** one `bool` per engine key (a fixed-size array), updated on key down
  and key up.
- **Answer** `isKeyDown(Key)` in O(1) with a single array read.

Because translation and storage live entirely here, gameplay code stays
backend-agnostic and only sees `aurora::Key` values.

Key design details:

- The state array is sized from the enum (`static_cast<size_t>(Key::Down) + 1`)
  so it always covers every key the engine defines.
- The mapping uses **scancodes** (physical positions), not keycodes, so
  controls are layout-independent: "the key on the left" means the same thing on
  any keyboard language.
- OS auto-repeat (`event.key.repeat`) is ignored so a held key does not
  re-trigger "pressed" logic.

## 3. How to use it

You normally do **not** construct `SDLInput` yourself. The runtime/engine creates
it, passes it to the event pump in the renderer, and injects it into the `Scene`
(so behaviors can reach it via `input()`).

The integration flow is:

1. The backend's event pump (`SDLRenderer::pumpEvents`) reads each SDL event.
2. It forwards each event to `SDLInput::handleSDLEvent(event)`.
3. `handleSDLEvent` translates the scancode and calls `onKeyDown` / `onKeyUp`.
4. Game logic calls `isKeyDown(Key)` every frame.

### Example: creating the backend and wiring it (engine-side)

```cpp
#include "systems/input/SDLInput.h"
#include "systems/render/SDLRenderer.h"   // event pump lives here

// Engine setup (conceptual). The renderer owns the event pump; the input
// backend just stores state.
aurora::SDLInput input;
aurora::IRenderer& renderer = /* your SDLRenderer instance */;

// Each frame, pump events into the input backend:
bool running = renderer.pumpEvents(input);   // pumpEvents calls handleSDLEvent
if (!running) {
    // user requested quit
}
```

## 4. API Reference

### 4.1 `SDLInput()` / `~SDLInput()`

Default constructor and destructor. All key states start `false` (nothing is
held). The destructor is `override` so deletion through an `IInput*` is safe.

**Example:**

```cpp
// Default construction: every key starts "up".
aurora::SDLInput input;
```

### 4.2 `bool isKeyDown(Key key) const override`

O(1) state read used by game logic each frame. Guard `Key::Unknown` (index 0) so
an untracked key can never report "down".

**Example:**

```cpp
// Inside gameplay code, via IInput*:
if (input->isKeyDown(aurora::Key::Space)) {
    // key is currently held
}
```

### 4.3 `void onKeyDown(Key key) override`

Marks `key` as **held**. Ignores `Key::Unknown`. Normally called indirectly from
`handleSDLEvent`, not directly by game code.

**Example:**

```cpp
// Conceptual: force a key state (e.g. tests or scripted input).
sdlInput.onKeyDown(aurora::Key::Enter);
```

### 4.4 `void onKeyUp(Key key) override`

Clears the held state for `key` (marks it **released**). Ignores `Key::Unknown`.
Normally called indirectly from `handleSDLEvent`.

**Example:**

```cpp
// Conceptual: release a forced key state.
sdlInput.onKeyUp(aurora::Key::Enter);
```

### 4.5 `void handleSDLEvent(const SDL_Event& event) override`

Routes a raw SDL event to the key-state bookkeeping. On `SDL_KEYDOWN` it ignores
OS auto-repeat (`event.key.repeat`) and calls `onKeyDown`; on `SDL_KEYUP` it
calls `onKeyUp`. The physical key is read from `event.key.keysym.scancode` and
translated with `toEngineKey`. Other event types are ignored.

The event pump (`SDLRenderer::pumpEvents`) calls this for every event, so all
key translation stays inside this backend.

**Example:**

```cpp
// Called by the event pump for every SDL event (conceptual):
// SDL_Event e;
// while (SDL_PollEvent(&e)) {
//     sdlInput.handleSDLEvent(e);
// }
```

### 4.6 `static Key toEngineKey(SDL_Scancode scancode)`

Private helper that maps an **SDL physical scancode** to an engine `Key`,
returning `Key::Unknown` for anything the engine does not track. It is the single
translation table between the backend and the engine's key enum. Because it uses
scancodes, the mapping is layout-independent.

**Example:**

```cpp
// Conceptual (private): how a pressed physical key becomes an engine key.
aurora::Key k = SDLInput::toEngineKey(SDL_SCANCODE_LEFT); // -> aurora::Key::Left
// Any unmapped scancode:
aurora::Key u = SDLInput::toEngineKey(SDL_SCANCODE_KP_PLUS); // -> aurora::Key::Unknown
```

## 5. Notes and edge cases

- **Layout-independent by design.** The mapping uses scancodes (physical
  positions), so `Key::A` means "the A position", not the typed character. This
  keeps controls consistent across keyboard languages.
- **`Key::Unknown` is always "up".** Both `isKeyDown` and the `onKeyUp`/`onKeyDown`
  setters explicitly ignore `Key::Unknown`, so an unmapped key can never be
  reported as held.
- **Auto-repeat is filtered.** `handleSDLEvent` skips `SDL_KEYDOWN` events with
  `event.key.repeat != 0`, so a held key does not fire repeated "pressed" events.
  The state remains `true` regardless.
- **State, not edges.** This backend stores *held* state only. "Just pressed this
  frame" is not tracked here — implement edge detection in game code if needed.
- **Fixed array sized from the enum.** `kKeyCount` is derived from the last key
  (`Key::Down`) plus one. If you add a new enumerator **after** `Key::Down`,
  update `kKeyCount` (or anchor it to the real last enumerator) so the array still
  covers every key. Also add the new case in `toEngineKey`.
- **Only the backend includes SDL.** Game code includes `IInput.h`/`key.h` and
  never this header, preserving backend-agnosticism.