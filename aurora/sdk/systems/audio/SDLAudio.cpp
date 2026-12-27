// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "SDLAudio.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#include <cstdio>

namespace aurora {

    SDLAudio::~SDLAudio() {
        // Guarantee resources are released even if the caller forgot shutdown().
        shutdown();
    }

    bool SDLAudio::init() {
        if (initialized_) return true;

        // SDL_mixer needs SDL's audio subsystem initialized first. If the game already initialized SDL for video this is a harmless no-op.
        if (SDL_WasInit(SDL_INIT_AUDIO) == 0) {
            if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
                std::fprintf(stderr, "[SDLAudio] SDL audio init failed: %s\n",
                             SDL_GetError());
                return false;
            }
        }

        // Open the mixer: frequency 44100, default format, 2 channels (stereo) 
        if (Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048) < 0) {
            std::fprintf(stderr, "[SDLAudio] Mix_OpenAudio failed: %s\n",
                         Mix_GetError());
            return false;
        }

        initialized_ = true;
        return true;
    }

    void SDLAudio::shutdown() {
        if (!initialized_) {
            // Still free any orphan chunk pointers defensively.
            for (auto& kv : chunks_) {
                if (kv.second) { Mix_FreeChunk(static_cast<Mix_Chunk*>(kv.second)); }
            }
            chunks_.clear();
            return;
        }

        for (auto& kv : chunks_) {
            if (kv.second) { Mix_FreeChunk(static_cast<Mix_Chunk*>(kv.second)); }
        }
        chunks_.clear();

        // Close the mixer (also closes the audio device) and mark unusable.
        Mix_CloseAudio();
        initialized_ = false;
    }

    bool SDLAudio::loadSfx(const std::string& key, const std::string& path) {
        if (!initialized_) {
            std::fprintf(stderr,
                "[SDLAudio] loadSfx('%s') ignored: audio not initialized.\n",
                key.c_str());
            return false;
        }
        // Idempotent: already cached -> nothing to do.
        if (chunks_.find(key) != chunks_.end()) return true;

        Mix_Chunk* chunk = Mix_LoadWAV(path.c_str());
        if (!chunk) {
            std::fprintf(stderr,
                "[SDLAudio] Mix_LoadWAV('%s') failed for key '%s': %s\n",
                path.c_str(), key.c_str(), Mix_GetError());
            return false;
        }
        chunks_.emplace(key, static_cast<void*>(chunk));
        return true;
    }

    bool SDLAudio::playSfx(const std::string& key, float volume) {
        if (!initialized_) return false;

        auto it = chunks_.find(key);
        if (it == chunks_.end()) {
            std::fprintf(stderr,
                "[SDLAudio] playSfx('%s'): key not loaded.\n", key.c_str());
            return false;
        }

        Mix_Chunk* chunk = static_cast<Mix_Chunk*>(it->second);

        // Clamp + convert to SDL_mixer's 0..128 per-channel volume.
        float v = volume;
        if (v < 0.0f) v = 0.0f;
        if (v > 1.0f) v = 1.0f;
        const int sdl_volume = static_cast<int>(v * 128.0f);

        // channel = -1 => pick the FIRST FREE channel. This is the polyphony
        // mechanism: overlapping impacts play simultaneously instead of cutting each other off.
        int channel = Mix_PlayChannel(-1, chunk, /*loops=*/0);

        if (channel < 0) {
            // No free channels (many simultaneous hits). Not an error we can
            // recover from; log once and continue.
            return false;
        }

        Mix_Volume(channel, sdl_volume);
        return true;
    }

    void SDLAudio::setMasterVolume(float volume) {
        if (!initialized_) return;
        if (volume < 0.0f) volume = 0.0f;
        if (volume > 1.0f) volume = 1.0f;
        // Mix_Volume(-1, v) sets the volume for ALL channels at once.
        Mix_Volume(-1, static_cast<int>(volume * 128.0f));
    }

    bool SDLAudio::isLoaded(const std::string& key) const {
        return chunks_.find(key) != chunks_.end();
    }

    bool SDLAudio::isInitialized() const {
        return initialized_;
    }

    // -- end aurora namespace 
} 