#pragma once
#include <string>
#include <vector>
#include <functional>
#include <iostream>
#include <vector>     // addede for the FIFO queue
#include <unordered_map>   // <-- Added (it has set, no map)
#include <cstddef>         // <-- added (for std::size_t)

namespace aurora {

    class World {

        public:

            static World& instance();              // Global access point ( Meyers singleton: constructed on first call, destroyed at exit.)

            
            // Type alias: any callable with no args and no return (free function, lambda, functor).
            // Single point of change if the handler signature ever needs parameters later.
            using Handler = std::function<void()>;

            // FASE 2: subscriptions are scoped by event type.
            // "event_type" partitions the dispatch; the returned token stays GLOBAL,
            // so a token uniquely identifies a handler across all event types.
            std::size_t subscribe(const std::string& event_type, Handler h);


            // Removes the handler under 'token' from the given type's list.
            // If that type's list becomes empty, the type entry is removed as well.
            void unsubscribe(const std::string& event_type, std::size_t token);


            // Phase #3: publish only ENQUEUES. Nothing runs until flush() is called.
            void publish(const std::string& event_type);

            // Phase 3: drains the queue in FIFO order and returns how many
            // events were dispatched. Events published inside a handler are
            // deferred to the NEXT flush (they land in the freshly-emptied queue_).
            std::size_t flush();

            /* Phase 4 -> wipe everything (queue + all subscriptions) and leave the bus
            reusable. Tokens issued BEFORE clear() are stale afterwards: further
            unsubscribe() calls with them are silent no-ops. next_id_ is NOT reset,
            so a token is unique for the lifetime of the process (no reuse). */
            
            void clear();

        private:
            World() = default; // only instance() can build it    
            World(const World&) = delete;
            World& operator=(const World&) = delete;


            /* 
                Outer key: event type. Inner key: global token.
                type -> (token -> handler)

                pseudo:
                --- map: [ map[token, handler()], ...>]
            */
            std::unordered_map<std::string,
                            std::unordered_map<std::size_t, Handler>> subscribers_;

            // FIFO queue of pending event types (Phase #3).
            std::vector<std::string> queue_;

            // Global ticket dispenser: unique across ALL event types.
            std::size_t next_id_ = 0;

            /* namespace aurora */
        }; 
} 