#include "world.h"
#include <utility>

namespace aurora {

    World& World::instance(){ 
        static World instance_; 
        return instance_; 
    }
    /**
     * Reminder — EventBus (Fase 1)
     *
     * subscribe:  "Give me a ticket, and remember my phone number under that ticket."
     *             -> take a fresh id from the dispenser, store the handler under that id, return the id.
     *             -> the returned token IS your identity; lose it and you can never unsubscribe.
     *
     * unsubscribe: "Erase whatever is stored under this ticket."
     *             -> erase by key. Unknown ticket = silent no-op (the STL already does this for you).
     *             -> does NOT touch other tickets; unsubscribing one handler never affects the rest.
     *
     * notify:     "Call every phone number in the list, once, right now."
     *             -> iterate all handlers and invoke each with no args.
     *             -> order is unspecified (unordered_map). Do NOT rely on insertion order.
     *             -> WARNING: mutating the bus (subscribe/unsubscribe) inside a handler while
     *                notify is iterating invalidates the iterator -> undefined behavior.
     *                That is exactly why Fase 3 introduces the queue.
     */

    std::size_t World::subscribe(const std::string& event_type, Handler h) {
        // 1. Take a new ticket from the dispenser.
        //    Post-increment: first ticket is 0, next_id_ becomes 1 after this line.
        const std::size_t token = next_id_++;  // Global token: unique across every event type.

        // operator[] creates the inner map for this type if it does not exist yet.
        // That fulfils the "create the group on first subscribe" requirement.
        subscribers_[event_type].emplace(token, std::move(h));

        // 3. Hand the ticket back so the caller can unsubscribe later.
        return token;
    }

    void World::unsubscribe(const std::string& event_type, std::size_t token) {
        // find (not operator[]): we must NOT create an empty group just to erase it.
        auto type_it = subscribers_.find(event_type);
        if (type_it == subscribers_.end()) return;   // unknown type -> silent no-op

        // Erase the token from this type's inner map. Unknown token -> no-op.
        type_it->second.erase(token);

        // Checklist 2.3: remove the group when it becomes empty.
        if (type_it->second.empty()) {
            subscribers_.erase(type_it);
        }
    }

    void World::publish(const std::string& event_type) {
        // Fase 3: only enqueue. Dispatch happens in flush().
        // No validation here: publishing to a never-subscribed type is fine and
        // is dropped silently during flush's dispatch loop.
        queue_.push_back(event_type);
    }

    std::size_t World::flush() {
        // Cost: O(1) — we swap internal buffers, no element copies.
        std::vector<std::string> local;
        local.swap(queue_);

        std::size_t dispatched = 0;

        for (const auto& event_type : local) {
            // Count this event as dispatched once (independent of handler count).
            // If nobody is subscribed, we count it as "seen" but not delivered:
            // the checklist says "drop silently", so we don't count it as a
            // successful dispatch. We only count when at least one handler runs.
            auto type_it = subscribers_.find(event_type);
            if (type_it == subscribers_.end()) continue;   // silent drop

            bool any_handler_ran = false;

            // Iterate the recipients of this specific type.
            // NOTE: mutating subscribers_ for this same type from inside a handler
            // can invalidate this iterator. Same caveat as Fase 1/2 — the queue
            // fixed the ordering/deferral problem, not in-map mutation. The MVP
            // forbids handlers from (un)subscribing peers of the SAME type mid-flush.
            for (auto& entry : type_it->second) {
                try {
                    entry.second();               // the handler itself
                    any_handler_ran = true;
                } catch (const std::exception& e) {
                    // One bad handler must not prevent the others from running.
                    std::cerr << "[World::flush] handler threw: " << e.what() << '\n';
                } catch (...) {
                    // Catch-all: unknown exceptions are swallowed per handler.
                    std::cerr << "[World::flush] handler threw an unknown exception\n";
                }
            }

            if (any_handler_ran) ++dispatched;
        }

        return dispatched;
    }
    
    void World::clear() {
        // Drop pending events first: after clear() nothing is scheduled to dispatch.
        queue_.clear();

        // Removes every type's inner map in one shot.
        subscribers_.clear();

        // NOTE: next_id_ is intentionally NOT reset. Tokens are unique for the
        // whole process lifetime; stale tokens become silent no-ops on unsubscribe.
    }


} // namespace aurora