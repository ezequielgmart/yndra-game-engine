#pragma once

#include <functional>
#include <typeindex>
#include <unordered_map>
#include <vector>
#include <cstddef>
#include <algorithm>   // std::remove_if

namespace aurora {

/*
 * EventBus
 * --------
 * A global, type-safe publish/subscribe bus (Unity-style "event" model).
 *
 * Design notes:
 *  - Dispatch is SYNCHRONOUS and IMMEDIATE: publish() invokes every registered
 *    handler for that event type right away, in registration order.
 *  - There is NO queue and NO flush(). If you need deferred/reordered behavior,
 *    do it at the call site with flags or an explicit pending-action buffer.
 *  - The bus knows NOTHING about game event types. It is generic over any type T.
 *    Concrete event structs (BallLostEvent, BrickDestroyedEvent, ...) live in the
 *    game project, never in the engine. That keeps the engine decoupled.
 *
 * IMPORTANT RULE FOR HANDLERS:
 *  Handlers run inline inside publish(). A handler MUST NOT destroy GameObjects
 *  or mutate collections that are currently being iterated. If a handler needs to
 *  trigger such work (level restart, object removal), it must set a flag and let
 *  the owning system consume it after the update/collision loop. This mirrors
 *  Unity's event model and avoids iterator invalidation during dispatch.
 */
class EventBus {
public:
    // Token returned by subscribe(); used to unsubscribe later.
    using Token = std::size_t;

    static EventBus& instance();

    /*
     * subscribe<T>(handler)
     * ---------------------
     * Registers a handler for event type T. Returns a token so the subscriber can
     * later call unsubscribe<T>(token). This is essential for components that
     * subscribe in their constructor and must unsubscribe in their destructor
     * (RAII), otherwise a dangling handler could run after the object is gone.
     *
     * `T` is deduced from the handler's parameter: subscribe<BallLostEvent>(...).
     * The body must live here in the header because this is a template.
     */
    template <typename T>
    Token subscribe(std::function<void(const T&)> handler) {
        // Each event type T gets its own entry, keyed by typeid(T). The stored
        // handlers are type-erased into a generic callable that takes the base
        // (void*) so different T can share the same map. See the internal dispatch
        // path: we re-cast back to T when publishing.
        //
        // NOTE: we wrap the caller's typed handler in a lambda that receives a
        // const void* and casts it back to T*. The cast is safe because handlers
        // are only ever invoked through publish<T>, which passes a real T.
        const std::type_index key = std::type_index(typeid(T));

        std::function<void(const void*)> erased =
            [handler](const void* payload) {
                handler(*static_cast<const T*>(payload));
            };

        const Token token = nextToken_++;
        handlers_[key].push_back(Entry{ token, std::move(erased) });

        // WHY `emplace`:
        //   emplace() constructs the pair in place directly from (token, key),
        //   so no default construction of type_index ever happens. The token is
        //   monotonically increasing (nextToken_++), so it can never collide and
        //   the insertion always succeeds — we don't need the returned iterator.
        tokenTypes_.emplace(token, key);

        return token;
    }

    /*
     * unsubscribe<T>(token)
     * ---------------------
     * Removes the handler registered with `token` for event type T. If the token
     * does not exist (already removed, or wrong type), this is a no-op.
     */
    template <typename T>
    void unsubscribe(Token token) {
        const std::type_index key = std::type_index(typeid(T));
        auto it = handlers_.find(key);
        if (it == handlers_.end()) return;

        auto& entries = it->second;
        entries.erase(
            std::remove_if(entries.begin(), entries.end(),
                [token](const Entry& e) { return e.token == token; }),
            entries.end()
        );

        tokenTypes_.erase(token);
    }

    /*
     * publish<T>(event)
     * -----------------
     * Synchronously invokes every handler registered for type T with `event`.
     * If nobody is listening, this does nothing. Handlers run in registration
     * order. IMPORTANT: do not mutate `event` from a handler; it is shared among
     * all handlers of that dispatch.
     *
     * The body must live in the header (template).
     */
    template <typename T>
    void publish(const T& event) const {
        const std::type_index key = std::type_index(typeid(T));
        auto it = handlers_.find(key);
        if (it == handlers_.end()) return;

        // Iterate over a copy of the entry list? For now we iterate in place,
        // but a handler that (un)subscribes during dispatch could invalidate this
        // vector. To stay safe against that, we copy the list before dispatching.
        // Cheap because handler lists are small; correctness over micro-optimizing.
        const auto snapshot = it->second;
        const void* payload = static_cast<const void*>(&event);

        for (const Entry& entry : snapshot) {
            entry.callback(payload);
        }
    }

private:
    struct Entry {
        Token token;                          // unique id for unsubscribing
        std::function<void(const void*)> callback;  // type-erased handler
    };

    EventBus() = default;

    std::unordered_map<std::type_index, std::vector<Entry>> handlers_;
    std::unordered_map<Token, std::type_index> tokenTypes_;
    Token nextToken_{0};
};

} // namespace aurora