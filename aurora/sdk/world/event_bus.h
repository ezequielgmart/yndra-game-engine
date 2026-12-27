// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

namespace aurora {

/*
 * EventBus (name-based)
 * -------------------------------
 * A global, SYNCHRONOUS publish/subscribe bus keyed by event NAME (a string),
 * not by a C++ type. C++, JSON and (later) Python all refer to events by the
 * same stable string id, so the same event can be emitted from anywhere.
 *
 * Design notes:
 *  - Dispatch is SYNCHRONOUS and IMMEDIATE: publish() invokes every registered
 *    handler for that event name right away, in registration order.
 *  - There is NO queue and NO flush().
 *  - The bus knows NOTHING about game event types. The set of valid event
 *    names and their payload schemas lives in EventRegistry (loaded once from
 *    project.json -> "game_events"). The bus asks the registry to validate.
 *
 * VALIDATION RULE (frozen by the user):
 *  - publish() validates the payload against the registry schema. If the event
 *    is unknown OR the payload does not match the schema, the bus logs the
 *    problem and DOES NOT dispatch. A malformed event never reaches handlers.
 *  - subscribe() on an unknown event logs a warning but still registers, so
 *    subscribers may be constructed before the registry is loaded.
 *
 * IMPORTANT RULE FOR HANDLERS:
 *  Handlers run inline inside publish(). A handler MUST NOT destroy GameObjects
 *  or mutate collections that are currently being iterated. If a handler needs
 *  to trigger such work, set a flag and let the owning system consume it after
 *  the update/collision loop.
 */
class EventBus {
public:
    // The payload travelling through the bus is plain JSON, so it can be built
    // from C++ today and from Python later without any LAYER knowing the other.
    using EventPayload = nlohmann::json;

    // Signature every listener implements. The payload is const: it is shared
    // by all handlers of one dispatch.
    using Handler = std::function<void(const EventPayload&)>;

    // Token returned by subscribe(); used to unsubscribe later.
    using Token = std::size_t;

    static EventBus& instance();

    Token subscribe(const std::string& eventName, Handler handler);
    void unsubscribe(const std::string& eventName, Token token);
    void publish(const std::string& eventName, const EventPayload& payload) const;

private:
    struct Entry {
        Token token;                 // unique id for unsubscribing
        Handler handler;             // the listener (was: std::function<void(const void*)>)
    };

    EventBus() = default;

    static bool validatePayload(const std::string& eventName,
                            const EventPayload& payload);

    std::unordered_map<std::string, std::vector<Entry>> handlers_;
    std::unordered_map<Token, std::string> tokenEvents_;
    Token nextToken_{0};
};

} // namespace aurora