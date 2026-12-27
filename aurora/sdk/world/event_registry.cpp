// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "event_registry.h"

#include <cstdio>
#include <unordered_set>

namespace aurora {

    namespace {

        // Types accepted by a schema (D2a). Single place; validation only.
        const std::unordered_set<std::string> kAllowedTypes = {
            "int", "float", "bool", "string", "gameobject"
        };

    } // namespace



EventRegistry& EventRegistry::instance() {
    static EventRegistry registry;
    return registry;
}

void EventRegistry::clear() {
    schemas_.clear();
}

bool EventRegistry::addEvent(const std::string& name, const FieldTypes& fields) {
    if (name.empty()) {
        std::fprintf(stderr, "[EventRegistry] addEvent: empty event name.\n");
        return false;
    }

    // Validate every field type up front so a bad type is caught at load time,
    // not later at publish time.
    for (const auto& [field, type] : fields) {
        if (kAllowedTypes.find(type) == kAllowedTypes.end()) {
            std::fprintf(stderr,
                "[EventRegistry] Event '%s' field '%s': unknown type '%s'.\n",
                name.c_str(), field.c_str(), type.c_str());
            return false;
        }
    }

    schemas_[name] = fields;
    return true;
}

bool EventRegistry::has(const std::string& name) const {
    return schemas_.find(name) != schemas_.end();
}

const EventRegistry::FieldTypes* EventRegistry::getSchema(const std::string& name) const {
    auto it = schemas_.find(name);
    if (it == schemas_.end()) return nullptr;
    return &it->second;
}

} // namespace aurora