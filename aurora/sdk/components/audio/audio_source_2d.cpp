// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#include "audio_source_2d.h"
#include "components/registry/component_registry.h"   
#include "world/world.h"                                 
#include "systems/audio/MAudio.h"               

namespace aurora {

    AudioSource2D::AudioSource2D(GameObject* owner)
        : Component(owner) {}

    bool AudioSource2D::play() const {
        // An empty clip is a valid "silent" source: nothing to play.
        if (clip_key_.empty()) return false;
        return playOnce(clip_key_, volume_);
    }

    bool AudioSource2D::playOnce(const std::string& key, float volume) {
        // Audio is optional: World may have no AudioManager (no backend
        // injected, or SDLAudio::init() failed). Fail silently so gameplay
        // keeps running, exactly like Input::isKeyDown() does for IInput.
        AudioManager* audio = World::instance().getAudioManager();
        if (audio == nullptr) return false;

        // play_key() lazy-loads the clip on first use and forwards to the
        // injected IAudio backend (SDLAudio). Polyphony is the backend's job.
        return audio->play_key(key, volume);
    }

    
    AURORA_REGISTER_COMPONENT("AudioSource2D", AudioSource2D);
} // namespace aurora

