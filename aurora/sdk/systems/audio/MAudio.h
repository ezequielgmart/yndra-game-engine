// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once
#include <string>
#include <vector>

namespace aurora {

    class IAudio;

    // Central audio service. Owns the logical-key -> sound resolution and
    // forwards playback to the injected IAudio backend. Exposed to scripts and
    // used by AudioSource2D. Lives in World (like the IInput pointer).
    class AudioManager {
    public:
        explicit AudioManager(IAudio* backend) : backend_(backend) {}

        // Resolve + load a SFX by logical key. 
        bool load_key(const std::string& key);

        // Play a SFX by key. If the key was not loaded yet it is loaded on
        // demand (lazy). `volume` is 0.0..1.0 (default 1.0).
        bool play_key(const std::string& key, float volume = 1.0f);

        // Master volume (0.0..1.0).
        void set_master_volume(float volume);

        bool is_loaded(const std::string& key) const;

    private:
        // Turn a logical key into an on-disk path relative to the assets root.
        // Kept private so the mapping rule lives in ONE place.
        std::string resolve_path(const std::string& key) const;

        IAudio* backend_ = nullptr;   // borrowed (game-owned, like IInput)
    };

} // namespace aurora