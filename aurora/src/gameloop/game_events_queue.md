/**
 * IMPORTANT This aims to be used in one-time events only like "player died","eat fruit"  
 * EventQueue (observer pattern)
 * -----------------------------
 * In-game publish/subscribe bus.
 *
 * Responsibilities:
 *   - `publish()` pushes an event onto a FIFO queue (nothing runs yet).
 *   - `subscribe()` registers a handler for a given event type and returns
 *     an `unsubscribe()` function so callers can stop listening.
 *   - `flush()` dispatches every queued event to the handlers subscribed to
 *     that event's type, then empties the queue.
 *
 * Design notes:
 *   - The queue is a plain ARRAY (ordered, FIFO). Subscribers are a
 *     Map<string, Set<handler>> (a Set guarantees no duplicate handlers and
 *     makes removal O(1)).
 *   - Publishers never know who listens; subscribers never know who publishes.
 *   - A failing handler is caught and logged so it cannot abort the frame and
 *     block the other scripts/handlers.
 *   - The engine does not know the event names; they come from the game config
 *     (inGameEvents.json) and are injected at runtime.
 */
