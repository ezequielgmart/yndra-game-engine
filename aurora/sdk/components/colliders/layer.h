// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#pragma once

#include <cstdint>   // uint8_t
#include <string>

namespace aurora { 

/*
 * Layer
 * -----
 * A small set of named collision categories. Two colliders
 * only resolve a contact if their layers are allowed to collide (the collision
 * matrix lives in World; the actual filtering lands in Step 3b).
 *
 * Why an enum class:
 *   - Readable and debuggable ("Enemy" instead of a magic 2).
 *   - Strongly typed: no accidental int mixups.
 *
 * Why a fixed set (not 32 arbitrary ints):
 *   - The engine is small; a curated list keeps intent explicit. Add a value
 *     here when a new category is genuinely needed.
 *
 * IMPORTANT: keep the underlying type small and stable. We use uint8_t and will
 * index a 32-entry matrix in World; as long as this enum has <= 32 entries, the
 * values can be used directly as matrix indices.
 */

    enum class Layer : std::uint8_t {
        Default = 0,   // Everything collides by default (current behavior)
        Player = 1,
        Enemy  = 2,
        Wall   = 3,
        UI     = 4,
        Trigger = 5,
        // Add new categories ABOVE this line, keeping Default = 0.
        Count  = 6     // Sentinel: number of layers (for matrix sizing). Not a real layer.
    };

    
    // Human-readable name for debugging/logs. Unknown values return "Unknown".
    inline const char* layerName(Layer layer) {
        switch (layer) {
            case Layer::Default: return "Default";
            case Layer::Player:  return "Player";
            case Layer::Enemy:   return "Enemy";
            case Layer::Wall:    return "Wall";
            case Layer::UI:      return "UI";
            case Layer::Trigger: return "Trigger";
            default:             return "Unknown";
        }
    }


    
    // Parse a layer from its name. Used later by the JSON loader.
    // Returns Layer::Default for empty/unknown strings so a typo is non-fatal.
    inline Layer layerFromName(const std::string& name) {
        if (name == "Default") return Layer::Default;
        if (name == "Player")  return Layer::Player;
        if (name == "Enemy")   return Layer::Enemy;
        if (name == "Wall")    return Layer::Wall;
        if (name == "UI")      return Layer::UI;
        if (name == "Trigger") return Layer::Trigger;
        return Layer::Default;
    }
}