// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once
#include "IAudio.h"
#include <unordered_map>
#include <string>

namespace aurora {

    // Concrete backend built on SDL2_mixer. This is the ONLY file that includes
    // SDL_mixer headers (dependency rule: SDL stays in the backends).
    class SDLAudio final : public IAudio {
        private:
            // key -> Mix_Chunk* (stored as void* to keep the SDL header out of the
            // .h; the real type is cast back inside SDLAudio.cpp).
            std::unordered_map<std::string, void*> chunks_;
            bool initialized_ = false;

        public:
            SDLAudio() = default;
            ~SDLAudio() override;

            bool init() override;
            void shutdown() override;

            bool loadSfx(const std::string& key, const std::string& path) override;
            bool playSfx(const std::string& key, float volume) override;

            void setMasterVolume(float volume) override;

            bool isLoaded(const std::string& key) const override;
            bool isInitialized() const override;
        };

    // -- end aurora namespace
} 