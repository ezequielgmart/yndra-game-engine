// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#include "MAudio.h"
#include "IAudio.h"
#include "world/world.h"

#include "data/resource_manager.h"

#include <cstdio>

namespace aurora {

    std::string AudioManager::resolve_path(const std::string& key) const {
        
        return ResourcesManager::devAudioPathFor(key);
    }

    bool AudioManager::load_key(const std::string& key) {
        
        if (!backend_) return false;

        const std::string path = resolve_path(key);
        if (path.empty()) {
            std::fprintf(stderr,
                "[AudioManager] Audio key '%s' not found in assets_index.json.\n",
                key.c_str());
            return false;
        }
        return backend_->loadSfx(key, path);
    }
    
    bool AudioManager::play_key(const std::string& key, float volume) {
        if (!backend_) return false;
        // Lazy-load on first use so scripts can just call play by key.
        if (!backend_->isLoaded(key)) {
            if (!load_key(key)) return false;
        }
        return backend_->playSfx(key, volume);
    }

    void AudioManager::set_master_volume(float volume) {
        if (backend_) backend_->setMasterVolume(volume);
    }

    bool AudioManager::is_loaded(const std::string& key) const {
        return backend_ && backend_->isLoaded(key);
    }

} // namespace aurora