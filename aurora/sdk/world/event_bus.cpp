#include "event_bus.h"

namespace aurora {

/*
 * Meyers singleton: a function-local static.
 * Since C++11 its initialization is guaranteed to be thread-safe and lazy
 * (created on first call). It is destroyed in reverse order of construction
 * when the program exits. This mirrors the behavior of the previous `World`.
 *
 * NOTE: this makes the bus a global singleton. It is intentional for now
 * (mirrors the existing World::instance()). If testing or multiple scenes/subsytems
 * later require isolation, the bus can be injected by reference instead.
 */
EventBus& EventBus::instance() {
    static EventBus bus;
    return bus;
}

} // namespace aurora