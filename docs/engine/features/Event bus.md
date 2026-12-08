# EventBus (Type-Safe Publish/Subscribe Bus)

## Index

1. [What it is](#1-what-it-is)
2. [Purpose](#2-purpose)
3. [How to use it](#3-how-to-use-it)
4. [API Reference](#4-api-reference)
   - [static EventBus& instance()](#41-static-eventbus-instance)
   - [Token subscribe<T>(std::function<void(const T&)> handler)](#42-token-subscribetstdfunctionvoidconst-t-handler)
   - [void unsubscribe<T>(Token token)](#43-void-unsubscribettoken-token)
   - [void publish<T>(const T& event) const](#44-void-publishtconst-t-event-const)
5. [Notes and edge cases](#5-notes-and-edge-cases)

---

## 1. What it is

`EventBus` is a **global, type-safe publish/subscribe bus** (a Unity-style
"event" model). Systems and components can `subscribe` handlers for a given event
type `T`, `publish` events of that type, and `unsubscribe` using a returned token.

It lives in `aurora/sdk/world/event_bus.h` / `.cpp` and is declared as
`class aurora::EventBus`.

Crucially, the bus **knows nothing about game event types** — it is generic over
any `T`. Concrete event structs (`BallLostEvent`, `BrickDestroyedEvent`, …) live
in the **game project**, never in the engine, keeping the engine decoupled.

## 2. Purpose

`EventBus` fulfills the role of **synchronous, decoupled messaging**:

- **Type-safe dispatch.** Handlers are registered per event type and invoked only
  with that type — the bus re-casts internally from a type-erased form back to
  `T` when publishing.
- **Synchronous and immediate.** `publish<T>()` invokes every registered handler
  for `T` **right away, in registration order**. There is **no queue and no
  `flush()`**; deferred/reordered behavior must be handled at the call site with
  flags or an explicit pending-action buffer.
- **RAII-friendly subscriptions.** `subscribe` returns a `Token` so components
  that subscribe in their constructor can `unsubscribe` in their destructor,
  preventing dangling handlers from running after the object is gone.
- **Global access via singleton.** `EventBus::instance()` yields the single
  shared bus, mirroring `World::instance()`.

## 3. How to use it

Components subscribe when they come alive, publish when something happens, and
unsubscribe when they are destroyed. All access goes through
`EventBus::instance()`.

### Example: subscribe, publish, unsubscribe

```cpp
#include "world/event_bus.h"

// A game-defined event type (lives in the game project, NOT the engine).
struct BallLostEvent { int remainingLives; };

// In a component's constructor / onInit:
auto& bus = aurora::EventBus::instance();

aurora::EventBus::Token token = bus.subscribe<BallLostEvent>(
    [this](const BallLostEvent& e) {
        // Runs synchronously inside publish().
        // Do NOT destroy GameObjects here; set a flag instead.
        pendingRestart_ = (e.remainingLives == 0);
    });

// Somewhere in gameplay, when the ball is lost:
bus.publish(BallLostEvent{ /*remainingLives=*/2 });

// In the component's destructor (RAII):
bus.unsubscribe<BallLostEvent>(token);
```

## 4. API Reference

### 4.1 `static EventBus& instance()`

Returns the single, shared `EventBus`. Implemented in the `.cpp` as a **Meyers
singleton** (function-local `static`), so it is lazily created on first use,
thread-safe since C++11, and destroyed at program exit. This mirrors
`World::instance()`.

**Example:**

```cpp
aurora::EventBus& bus = aurora::EventBus::instance(); // always the same object
```

### 4.2 `Token subscribe<T>(std::function<void(const T&)> handler)`

Registers `handler` for event type `T` and returns a `Token` (`std::size_t`) that
can later be passed to `unsubscribe<T>()`. `T` is deduced from the handler's
parameter (or given explicitly, e.g. `subscribe<BallLostEvent>(...)`).

Behavior:

- Keys the subscription by `std::type_index(typeid(T))`, so each event type has
  its own handler list.
- **Type-erases** the caller's typed handler into a `std::function<void(const void*)>`
  that re-casts the pointer back to `const T*` before calling the real handler.
  The cast is safe because handlers are only ever invoked through `publish<T>`,
  which passes a genuine `T`.
- Allocates a unique token from a monotonically increasing counter
  (`nextToken_++`) and records `token → type` in `tokenTypes_`, so
  `unsubscribe<T>(token)` and internal bookkeeping stay consistent.

A template, so its body lives in the header.

**Example:**

```cpp
auto token = aurora::EventBus::instance().subscribe<BallLostEvent>(
    [](const BallLostEvent& e) { /* react to ball lost */ });
```

### 4.3 `void unsubscribe<T>(Token token)`

Removes the handler registered with `token` for event type `T`. It searches that
type's entry list and erases the matching `Entry` (via
`std::remove_if`), then erases the token from `tokenTypes_`.

If the type has no subscribers, or the token is not present (already removed, or
belongs to a different type), it is a **no-op** — no error, no exception.

A template, so its body lives in the header.

**Example:**

```cpp
aurora::EventBus::instance().unsubscribe<BallLostEvent>(token); // safe even if already gone
```

### 4.4 `void publish<T>(const T& event) const`

**Synchronously** invokes every handler registered for type `T` with `event`, in
**registration order**. If nobody is subscribed to `T`, it does nothing.

Behavior:

- **Snapshots the handler list** (`const auto snapshot = it->second;`) before
  dispatching, so a handler that (un)subscribes **during** dispatch cannot
  invalidate the vector being iterated. This is a deliberate
  correctness-over-micro-optimization choice; handler lists are small.
- Passes a `const void*` payload (the address of `event`) into each erased
  callback, which re-casts it back to `const T*`.
- `event` is **shared** among all handlers of that dispatch — handlers must not
  mutate it.

Marked `const` (publishing does not change the bus's own observable state, only
runs callbacks). A template, so its body lives in the header.

**Example:**

```cpp
// Fires every BallLostEvent handler immediately, in registration order.
aurora::EventBus::instance().publish(BallLostEvent{ /*remainingLives=*/2 });
```

## 5. Notes and edge cases

- **Synchronous & immediate — no queue.** `publish` runs handlers inline. There
  is no deferred dispatch and no `flush()`. If you need deferred or reordered
  behavior, implement it at the call site (flags, pending-action buffer).
- **Handlers MUST NOT destroy objects mid-dispatch.** A handler runs inline inside
  `publish()`. It must **not** destroy `GameObject`s or mutate collections
  currently being iterated. If a handler needs to trigger such work (level
  restart, object removal), **set a flag** and let the owning system consume it
  *after* the update/collision loop. This avoids iterator invalidation during
  dispatch.
- **Do not mutate the event.** The `event` passed to `publish` is shared across
  all handlers of that dispatch; treat it as read-only (the parameter is
  `const T&`).
- **Snapshot makes (un)subscribe-during-dispatch safe.** Because `publish`
  iterates a copy, subscribing or unsubscribing from within a handler will not
  invalidate the current dispatch. Note the consequence: a handler subscribed
  *during* the current publish will **not** receive the event being dispatched —
  it takes effect starting from the *next* publish.
- **Always unsubscribe in the destructor (RAII).** Components that subscribe must
  unsubscribe with their token — otherwise a stale handler can fire after the
  object is destroyed (dangling `this`). Subscribe in constructor/`onInit`,
  unsubscribe in the destructor.
- **Tokens are unique and monotonic.** Tokens come from `nextToken_++` and are
  never reused. `unsubscribe` is a safe no-op for unknown/already-removed tokens.
- **`unsubscribe` is per-type.** You must call `unsubscribe<T>(token)` with the
  same `T` used at `subscribe` time. (The bus also tracks each token's type
  internally in `tokenTypes_`, but the public API still requires the `T`.)
- **The bus is decoupled from event types.** `EventBus` is generic over any `T`;
  concrete event structs belong to the game project, not the engine. This keeps
  the engine reusable across games.
- **Global singleton.** Like `World`, the bus is a global. Intentional for now;
  if testing/multi-scene isolation is needed later, it can be injected by
  reference instead of accessed via `instance()`.
- **Dispatch cost is linear in subscribers.** Each publish copies the (small)
  handler list and calls each callback; fine for this engine's scene sizes, but
  avoid publishing high-frequency events to large subscriber sets.
- **No thread safety.** Subscriptions and dispatch are unsynchronized; use from
  the single game loop only.