// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once
#include <string>

// Abstract audio interface. Mirrors the IRenderer/IInput philosophy: the engine
// depends only on this contract, never on SDL_mixer. A different backend
// (e.g. OpenAL, SoLoud) could implement it without touching game code.
namespace aurora { 

    class IAudio { 
        
        public: 

            virtual ~IAudio() = default; 
            virtual bool init() = 0;
            virtual  void shutdown() = 0;

            // ---- Resource loading (logical key -> loaded sound) ----
            virtual bool loadSfx(const std::string& key, const std::string& path) = 0;

            // ---- Playback (gameplay, every collision) ----
            // Play a previously loaded SFX. Uses a FREE channel (polyphony: several
            // overlapping hits are played at once, like Unity's PlayOneShot).
            // `volume` is 0.0..1.0. Returns false if the key is unknown.
            virtual bool playSfx(const std::string& key, float volume) = 0;

            // ---- Global mix ----
            // Master volume, 0.0..1.0 (applied to every channel / future music).
            virtual void setMasterVolume(float volume) = 0;

            
            // ---- Queries (used by the AudioManager cache) ----
            virtual bool isLoaded(const std::string& key) const = 0;
            virtual bool isInitialized() const = 0;

    };

    // --- end aurora namespace
}