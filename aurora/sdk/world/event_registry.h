// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once

#include <string>
#include <unordered_map>

namespace aurora { 

    /*
        EventRegistry
        -------------
            Single source of truth for event NAMES -> payload schema, loaded from
            project.json -> "game_events". C++, JSON and Python all refer to events by
            NAME (a stable string id); there is no C++ type involved.

            Schema for one event:
                "BallLostEvent": { "payload": { "remainingLives": "int" } }

            Field types accepted: int, float, bool, string, gameobject.
            A "semantic" check only: the registry validates that published payloads
            declare the expected fields/types; it owns no game logic.
    */

    class EventRegistry { 

        public: 

            using FieldTypes = std::unordered_map<std::string, std::string>;

            static EventRegistry& instance();

            EventRegistry(const EventRegistry&) = delete;
            EventRegistry& operator=(const EventRegistry&) = delete;

            void clear();

            bool addEvent(const std::string& name, const FieldTypes& fields);
            
            bool has(const std::string& name) const;
            const FieldTypes* getSchema(const std::string& name) const;

        private: 
                
            EventRegistry() = default;

            std::unordered_map<std::string, FieldTypes> schemas_;
    };

    // end namespace aurora
}