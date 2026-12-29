// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once
#include "components/component_base.h"
#include <string>

/*
 * AudioSource2D
 * --------------
 * Per-GameObject sound emitter.
 *
 * The component stores a LOGICAL key (e.g. "brick_break"), never a disk path:
 * the mapping key -> bytes lives in ResourcesManager and the Mix_Chunk cache
 * lives in SDLAudio. This component only knows how to ask the AudioManager
 * (owned by World) to play that key.
 *
 * It holds NO sound data and NO playing state: playback is fire-and-forget
 * through SDL_mixer's free-channel selection (polyphony), so several
 * overlapping hits play at once.
 */
namespace aurora {

    class AudioSource2D : public Component {
    public:
        explicit AudioSource2D(GameObject* owner);

        // Logical clip key (e.g. "bounce_paddle"). Set from JSON `clip`.
        void setClipKey(const std::string& key) { clip_key_ = key; }
        const std::string& getClipKey() const { return clip_key_; }

        // Per-source volume, 0.0..1.0. Set from JSON `volume`.
        void setVolume(float volume) { volume_ = volume; }
        float getVolume() const { return volume_; }

        // Play this component's clip through the World's AudioManager.
        // Lazy-loads the clip on first use. Safe no-op if the key is empty
        // or no audio backend is attached to World.
        bool play() const;

        // Play ANY logical key without an owning component. Used by scripts
        // via aurora.play_sfx(key, volume) and by gameplay code that has no
        // AudioSource2D attached.
        static bool playOnce(const std::string& key, float volume = 1.0f);

    private:
        std::string clip_key_;
        float volume_ = 1.0f;
    };

} // namespace aurora