// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "event_bus.h"
#include "world/event_registry.h"

#include <algorithm>   // std::remove_if
#include <cstdio>      // std::fprintf

namespace aurora {

namespace {

    // Returns true if `value` matches the engine type name used in project.json.
    // Allowed types: int, float, bool, string, gameobject.
    bool jsonMatchesType(const nlohmann::json& value, const std::string& typeName) {
        if (typeName == "int")     return value.is_number_integer();
        if (typeName == "float")   return value.is_number();
        if (typeName == "bool")    return value.is_boolean();
        if (typeName == "string")  return value.is_string();

        // A GameObject cannot travel by pointer through JSON: it goes as the
        // GameObject id (int) or null (no object). The handler resolves the id.
        if (typeName == "gameobject") {
            return value.is_null() || value.is_number_integer();
        }

        return false;   // unknown type name -> nothing matches
    }

} // unnamed namespace


/*
 * Meyers singleton: function-local static, lazily created on first call and
 * destroyed in reverse construction order at program exit.
 */
EventBus& EventBus::instance() {
    static EventBus bus;
    return bus;
}

EventBus::Token EventBus::subscribe(const std::string& eventName, Handler handler) {
    // 1) Warn early about a typo, but still register: a subscriber may be built
    //    before the registry is loaded, or the project may simply be unloaded.
    if (!EventRegistry::instance().has(eventName)) {
        std::fprintf(stderr,
                     "[EventBus] Warning: subscribing to undeclared event '%s'.\n",
                     eventName.c_str());
    }

    // 2) Assign a unique token, store the handler, and remember which event
    //    the token belongs to (so unsubscribe() only needs the token + name).
    const Token token = nextToken_++;
    handlers_[eventName].push_back(Entry{ token, std::move(handler) });
    tokenEvents_.emplace(token, eventName);

    // 3) Hand the token back so the subscriber can later unsubscribe (RAII).
    return token;
}

void EventBus::unsubscribe(const std::string& eventName, Token token) {
    auto it = handlers_.find(eventName);
    if (it == handlers_.end()) return;

    auto& entries = it->second;
    entries.erase(
        std::remove_if(entries.begin(), entries.end(),
            [token](const Entry& e) { return e.token == token; }),
        entries.end());

    tokenEvents_.erase(token);
}

void EventBus::publish(const std::string& eventName,
                       const EventPayload& payload) const {
    // 1) Validate against the registry schema. On failure, log and DO NOT
    //    dispatch: a malformed event must never reach a handler.
    if (!validatePayload(eventName, payload)) return;

    // 2) Nobody listening -> nothing to do.
    auto it = handlers_.find(eventName);
    if (it == handlers_.end()) return;

    // 3) Dispatch over a COPY of the entry list, so a handler that subscribes
    //    or unsubscribes during dispatch cannot invalidate this iteration.
    const auto snapshot = it->second;
    for (const Entry& entry : snapshot) {
        entry.handler(payload);
    }
}

bool EventBus::validatePayload(const std::string& eventName,
                               const EventPayload& payload) {
    // 1) The event must be declared in project.json -> "game_events".
    const EventRegistry::FieldTypes* schema =
        EventRegistry::instance().getSchema(eventName);
    if (!schema) {
        std::fprintf(stderr,
                     "[EventBus] Refusing to publish unknown event '%s' "
                     "(not declared in project.json).\n",
                     eventName.c_str());
        return false;
    }

    // 2) The payload must be a JSON object (even an empty one).
    if (!payload.is_object()) {
        std::fprintf(stderr,
                     "[EventBus] Refused: payload for '%s' is not a JSON object.\n",
                     eventName.c_str());
        return false;
    }

    // 3) Every declared field must be present and have the right type.
    for (const auto& [fieldName, typeName] : *schema) {
        if (!payload.contains(fieldName)) {
            std::fprintf(stderr,
                         "[EventBus] Refused: event '%s' missing field '%s'.\n",
                         eventName.c_str(), fieldName.c_str());
            return false;
        }
        if (!jsonMatchesType(payload.at(fieldName), typeName)) {
            std::fprintf(stderr,
                         "[EventBus] Refused: event '%s' field '%s' expected type "
                         "'%s'.\n",
                         eventName.c_str(), fieldName.c_str(), typeName.c_str());
            return false;
        }
    }

    // 4) No undeclared extra fields (keeps C++/JSON/Python payloads in sync).
    for (const auto& [fieldName, value] : payload.items()) {
        if (schema->find(fieldName) == schema->end()) {
            std::fprintf(stderr,
                         "[EventBus] Refused: event '%s' has undeclared field "
                         "'%s'.\n",
                         eventName.c_str(), fieldName.c_str());
            return false;
        }
    }

    return true;
}

} // namespace aurora