# Event Bus (`World`) — Implementation & Usage Guide

This document describes the event bus / observer system implemented in `World`, built incrementally across Fases 1 to 4. It is a FIFO, type-scoped event bus with token-based unsubscription, deferred dispatch, and safe handler isolation.

---

## 1. Overview

`World` is a **Meyers singleton** that acts as the game's global **event bus**. Entities (observers) subscribe handlers to a named **event type**; publishers enqueue events by type; a once-per-frame `flush()` dispatches them **FIFO** to the subscribed handlers.

### Core concepts

| Concept | Meaning |
|---------|---------|
| **Event type** | A `std::string` name (e.g. `"ball_lost"`, `"brick_hit"`). Partitions who gets called. |
| **Token** | A `std::size_t` unique **for the whole process**. Identifies one handler for unsubscription. Global, never reused. |
| **Handler** | `std::function<void()>` — any callable with no args and no return. |
| **Publish** | Enqueues an event type. Does **not** dispatch immediately (Fase 3). |
| **Flush** | Drains the queue in FIFO order and calls the matching handlers. |
| **Deferred dispatch** | Events published *inside* a handler are processed on the **next** `flush()`, not the current one. |

### Design decisions (locked in)

- **Token is global**, not per-type. One counter, unique across every event type for the process lifetime.
- **`next_id_` is never reset** — not even by `clear()`. This prevents token reuse after a wipe.
- **Type scoping**: `subscribers_` is `type -> (token -> handler)`. Dispatch only touches the requested type's list.
- **Deferred FIFO queue**: `publish` enqueues; `flush` swaps the queue, then dispatches. This removes the iterator-invalidation problem of immediate dispatch and makes "publish inside a handler" go to the next batch.
- **No payload** (`std::any`) and **no threading** in this MVP. Not part of the concept yet.

---

## 2. Public API

```cpp
namespace aurora {

class World {
public:
    // Global access point (Meyers singleton: constructed on first call,
    // destroyed at program exit, thread-safe initialization since C++11).
    static World& instance();

    // Any callable with no args and no return.
    using Handler = std::function<void()>;

    // FASE 2: subscribe a handler to a named event type.
    // Returns a GLOBAL token (unique for the process lifetime) used to unsubscribe.
    std::size_t subscribe(const std::string& event_type, Handler h);

    // Remove the handler under `token` from `event_type`'s list.
    // Unknown type or token => silent no-op. Empty group is pruned.
    void unsubscribe(const std::string& event_type, std::size_t token);

    // FASE 3: enqueue an event type. Nothing runs until flush().
    // Publishing to a type with no subscribers is allowed and dropped silently at flush.
    void publish(const std::string& event_type);

    // FASE 3: drain the queue in FIFO order; returns how many events were dispatched.
    // Events published inside a handler are deferred to the NEXT flush.
    std::size_t flush();

    // FASE 4: wipe queue + all subscriptions; the bus is reusable afterwards.
    // Tokens issued before clear() become stale (silent no-op on unsubscribe).
    void clear();

private:
    World() = default;
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // type -> (token -> handler)
    std::unordered_map<std::string,
                       std::unordered_map<std::size_t, Handler>> subscribers_;

    // FIFO queue of pending event types.
    std::vector<std::string> queue_;

    // Global ticket dispenser: unique across ALL event types, never reset.
    std::size_t next_id_ = 0;
};

} // namespace aurora
```

---

## 3. Internal structure & rationale

### `subscribers_` — type-scoped subscription registry

```
subscribers_
  ├── "ball_lost"  ──► { 0: lambda_Player_1, 7: lambda_Hud }
  ├── "brick_hit"  ──► { 3: lambda_Score }
  └── "level_won"  ──► { }
```

- **Outer key** = event type → partitions dispatch.
- **Inner key** = global token → O(1) erase of a specific handler.
- **Complexity**: `subscribe`/`unsubscribe` are O(1) average; `flush` is O(k) per event where `k` is the number of handlers for that type only.

### `queue_` — FIFO pending events

- `publish` uses `queue_.push_back(type)`.
- `flush` swaps it into a local vector (O(1)) and leaves `queue_` empty, so anything published during dispatch lands in the *new* queue and runs on the *next* flush.

### `next_id_` — global ticket dispenser

- Monotonic, never reset. Guarantees a token can never be reused, even across `clear()`.
- This is the reason a stale token after `clear()` is a safe no-op instead of colliding with a new subscriber.

---

## 4. Method implementation reference

### `instance()`

```cpp
World& World::instance() {
    // Meyers singleton: one instance, thread-safe init (C++11), auto-destroyed at exit.
    static World instance_;
    return instance_;
}
```

### `subscribe`

```cpp
std::size_t World::subscribe(const std::string& event_type, Handler h) {
    // Global token: unique across every event type.
    const std::size_t token = next_id_++;

    // operator[] creates the inner map for this type if it does not exist yet.
    subscribers_[event_type].emplace(token, std::move(h));

    return token;
}
```

- `operator[]` is safe here because it only creates the inner map (never iterated at this point).
- `std::move(h)` avoids copying the lambda.

### `unsubscribe`

```cpp
void World::unsubscribe(const std::string& event_type, std::size_t token) {
    // find (not operator[]): do NOT create an empty group just to erase it.
    auto type_it = subscribers_.find(event_type);
    if (type_it == subscribers_.end()) return;   // unknown type -> silent no-op

    type_it->second.erase(token);                // unknown token -> no-op

    // Prune empty groups so publish() can short-circuit on find().
    if (type_it->second.empty()) {
        subscribers_.erase(type_it);
    }
}
```

- `find` instead of `operator[]` to avoid creating an empty group.
- `erase` is a silent no-op when the token is absent (also covers stale tokens after `clear()`).

### `publish`

```cpp
void World::publish(const std::string& event_type) {
    // Fase 3: only enqueue. Dispatch happens in flush().
    // No validation here: publishing to a never-subscribed type is dropped silently at flush.
    queue_.push_back(event_type);
}
```

### `flush`

```cpp
std::size_t World::flush() {
    // O(1) swap of internal buffers; queue_ is empty for the next publish batch.
    std::vector<std::string> local;
    local.swap(queue_);

    std::size_t dispatched = 0;

    for (const auto& event_type : local) {
        auto type_it = subscribers_.find(event_type);
        if (type_it == subscribers_.end()) continue;   // silent drop

        bool any_handler_ran = false;

        for (auto& entry : type_it->second) {
            try {
                entry.second();
                any_handler_ran = true;
            } catch (const std::exception& e) {
                // One bad handler must not prevent the others from running.
                std::cerr << "[World::flush] handler threw: " << e.what() << '\n';
            } catch (...) {
                std::cerr << "[World::flush] handler threw an unknown exception\n";
            }
        }

        if (any_handler_ran) ++dispatched;
    }

    return dispatched;
}
```

- **FIFO**: `local` is iterated in the same order events were pushed.
- **Deferred nested publishes**: because `queue_` was emptied by the swap, any `publish` during this loop is deferred to the next flush.
- **Handler isolation**: `try/catch` per handler; one exception does not stop the rest.
- **Return value**: number of events with at least one handler run (a "delivered" event counts once, regardless of handler count).
- **Caveat**: a handler that `subscribe`/`unsubscribe`s peers of the **same type** during flush can invalidate the inner-map iterator. The queue fixes ordering/deferral, not in-map mutation. The MVP forbids same-type mutation from inside a handler mid-flush.

### `clear`

```cpp
void World::clear() {
    // Drop pending events first: after clear() nothing is scheduled to dispatch.
    queue_.clear();

    // Removes every type's inner map in one shot.
    subscribers_.clear();

    // NOTE: next_id_ is intentionally NOT reset. Tokens are unique for the
    // whole process lifetime; stale tokens become silent no-ops on unsubscribe.
}
```

---

## 5. Frame integration

`publish()` only enqueues. To actually run handlers, the game loop must call `flush()` once per frame, **after** simulation (movement + collisions) and **before** presenting the frame.

```cpp
void LevelBase::update() {
    if (!renderer_) return;

    renderer_->beginFrame();
    renderer_->clear({30, 30, 40, 255});

    for (auto& obj : game_objs_) {
        obj->onUpdate();
    }

    checkCollisions();            // state resolved for this frame

    // Fase 3: dispatch everything enqueued this frame (FIFO).
    // Events published inside a handler go to the next frame's flush.
    World::instance().flush();

    renderer_->endFrame();
}
```

- Placing `flush()` after `checkCollisions()` lets handlers read the resolved frame state.
- Placing it before `endFrame()` still allows handlers to draw this frame if needed.

---

## 6. Usage patterns

### Subscribe in constructor, unsubscribe in destructor (RAII)

The most common mistake is subscribing in `onInit()` (which may be called more than once) and defaulting the token to `0` (which would unsubscribe someone else's ticket). Do it in the **constructor** and protect the destructor with a sentinel.

```cpp
// Handler should be a *reaction*, not the movement logic itself
// (movement already runs in onUpdate()).
Player::Player(const std::string& sprite, IRenderer* renderer, IInput* input)
    : GameObject(sprite, renderer, input),
      on_life_lost_(World::instance().subscribe("ball_lost", [this]() {
          loseALife();
      }))
{}

Player::~Player() {
    // Sentinel: -1 means "never subscribed"; avoid erasing token 0 by accident.
    if (on_life_lost_ != static_cast<std::size_t>(-1)) {
        World::instance().unsubscribe("ball_lost", on_life_lost_);
    }
}
```

In the header:

```cpp
// Invalid token marker so we never unsubscribe a real ticket by default.
static constexpr std::size_t kInvalidToken = static_cast<std::size_t>(-1);
std::size_t on_life_lost_ = kInvalidToken;
```

### Publish where the event actually happens

Do **not** publish every frame "just because". Publish at the point where the discrete event occurs:

```cpp
void Ball::ballRebounding() {
    // ...
    if (nextY > playableFieldHeight) {   // ball fell below the field
        World::instance().publish("ball_lost");   // discrete event
        paddle_->loseALife();
        restart();
    }
    // ...
}
```

### Multiple observers on the same event

```cpp
auto& bus = aurora::World::instance();

bus.subscribe("brick_hit", [&score]() { score += 10; });          // scoring
bus.subscribe("brick_hit", []()        { /* play sound */ });     // audio
bus.subscribe("brick_hit", []()        { /* particles */ });      // vfx

bus.publish("brick_hit");   // enqueue
bus.flush();                // all three run (FIFO for the queue order)
```

Observers are fully decoupled from the publisher: `Ball` knows nothing about score, audio, or particles.

---

## 7. Mental model

```
Player ctor ── subscribe("ball_lost", lambda) ──► World["ball_lost"][token] = lambda

Ball falls ── publish("ball_lost") ──► queue_ = ["ball_lost"]

level update ── flush() ──► swap queue_ ──► iterate local:
                                 └─► run all handlers of "ball_lost"
                                         └─► Player::loseALife()
```

Key invariants:

- The **publisher** and the **observer** never reference each other. They only share the event type name.
- An **event published inside a handler** does not run in the current `flush()`.
- **Token lifetime**: valid from `subscribe` until `unsubscribe` or `clear()`. After `clear()`, old tokens are silent no-ops.
- **`next_id_` never resets**: a token is never reused.

---

## 8. `clear()` and the event bus vs. level objects

`clear()` wipes the **bus**, not the game objects. After `clear()`:

- The queue is empty.
- No handlers are subscribed.
- The bus is fully reusable: a new `subscribe("x", ...)` recreates the group.

**Important:** `clear()` is **not** the right tool to "rebuild the level" or "respawn bricks". If you call `clear()` while entities that already subscribed are still alive, those entities become **muted**: they still hold their token, but no one is listening. To silence a specific event, use `unsubscribe(type, token)`.

Rebuild strategy:

| Goal | Correct approach |
|------|------------------|
| Rebuild the whole level from scratch | Destroy the level (its destructors unsubscribe every entity) and create a new one, then call `loadLevel()`. |
| Rebuild the whole level on the same object | Add a `resetLevel()` that clears `game_objs_` (destructors unsubscribe), then rebuild. |
| Respawn only the brick grid | Remove the existing bricks (destructors unsubscribe) and call `buildBrickGrid()` again. |

Do **not** use `World::clear()` for these — it does not destroy objects and muting live observers is rarely what you want.

---

## 9. Testing the bus manually (no framework)

These snippets are meant for a scratch `main`/demo, **not** the game repo. They validate the FIFO, deferral, handler-isolation, and `clear()` behaviors.

```cpp
auto& w = aurora::World::instance();

// FIFO order
w.subscribe("A", []{ std::cout << "A\n"; });
w.subscribe("B", []{ std::cout << "B\n"; });
w.subscribe("C", []{ std::cout << "C\n"; });
w.publish("A"); w.publish("B"); w.publish("C");
std::size_t n = w.flush();   // prints A, B, C -> n == 3

// Deferred nested publish: D must appear only on the NEXT flush
w.subscribe("A", [&w]{ std::cout << "A2 (publishes D)\n"; w.publish("D"); });
w.subscribe("D", []{ std::cout << "D\n"; });
w.publish("A");
w.flush();   // prints A, A2   (no D)
w.flush();   // prints D

// Handler isolation: a throwing handler must not stop the rest
w.subscribe("boom", []{ throw std::runtime_error("boom"); });
w.subscribe("boom", []{ std::cout << "still ran\n"; });
w.publish("boom");
w.flush();   // logs the throw, still prints "still ran"

// clear(): wipe + reuse
w.clear();
w.publish("A");
std::size_t after_clear = w.flush();   // 0: nothing pending, nobody subscribed
w.subscribe("A", []{ std::cout << "new A\n"; });
w.publish("A");
std::size_t after_resub = w.flush();   // 1: new handler ran
```

Expected outcomes:

| Check | Expected |
|-------|----------|
| FIFO order | A, B, C printed in order; `n == 3` |
| Nested publish deferred | D printed only on the second `flush()` |
| Handler isolation | Throw logged; subsequent handler still runs |
| `clear()` empties the bus | `after_clear == 0` |
| Bus reusable after `clear()` | `after_resub == 1`, new handler runs |
| Stale token after `clear()` | `unsubscribe(type, old_token)` is a silent no-op |

---

## 10. Checklist coverage summary

| Phase | Item | Status |
|-------|------|--------|
| **1** | `std::function<void()>` handler | ✅ |
| **1** | token -> handler storage | ✅ (now nested by type) |
| **1** | `subscribe` returns token | ✅ |
| **1** | immediate dispatch | ✅ (superseded by `flush`) |
| **1** | `unsubscribe(token)` | ✅ (now type-scoped) |
| **2** | `unordered_map<string, unordered_map<size_t, Handler>>` | ✅ |
| **2** | `subscribe(type, handler)` creates group on demand | ✅ |
| **2** | `unsubscribe(type, token)` + prune empty groups | ✅ |
| **2** | `publish(type)` type-scoped | ✅ (now enqueues) |
| **3** | `std::vector<std::string> queue_`, publish enqueues | ✅ |
| **3** | `flush()` with buffer swap | ✅ |
| **3** | FIFO preserved | ✅ |
| **3** | nested publish deferred to next batch | ✅ |
| **3** | `flush()` returns dispatched count | ✅ |
| **3** | per-handler `try/catch` | ✅ |
| **4** | `clear()` wipes queue + subscriptions, reusable | ✅ |

**Out of scope for this MVP:** `std::any` payloads, threading/mutex, refactoring `World` out of the singleton, `enum class` event types, payload-carrying handlers.

---

## 11. Quick reference card

```cpp
auto& bus = aurora::World::instance();

// Subscribe (store the token!)
std::size_t tok = bus.subscribe("event_name", [/* capture */]{ /* react */ });

// Unsubscribe (silent no-op if stale/unknown)
bus.unsubscribe("event_name", tok);

// Publish -> enqueues only
bus.publish("event_name");

// Dispatch the queue (once per frame, after simulation)
std::size_t delivered = bus.flush();

// Wipe the whole bus (not the game objects)
bus.clear();
```

Rules of thumb:

1. **Subscribe** in a constructor; **unsubscribe** in the destructor. Default the token to a sentinel, never `0`.
2. **Publish** at the exact point the discrete event occurs, never once per frame "for free".
3. **`flush()`** once per frame, in the game/level update.
4. **Never** reuse tokens or reset `next_id_`.
5. **Do not** `clear()` to rebuild the level; destroy objects or remove them explicitly.
