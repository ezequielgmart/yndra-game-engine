// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once
#include "systems/render/render_types.h"
#include <memory>                  
#include "clock/clock.h"
#include "clock/time.h"

namespace aurora {
    class IRenderer;   // now aurora::IRenderer

    class ResourcesManager;   // NEW: forward declaration

    // Owns the main loop. Drives any Scene generically: pump input, update,
    // render, present. It knows NOTHING about brick_breakers.
    class Runtime {
    public:

        // Constructor now takes an optional clear color so the loop no longer
        // hard-codes {0,0,0,255}. Default value keeps source compatibility with
        // any existing caller that only passed a renderer.
        explicit Runtime(IRenderer* renderer, Color clearColor = Color{0, 0, 0, 255});
        ~Runtime();
        void run();   // blocks until the user quits


        /*

            NEW: exposes the owned manager so game code can load levels/assets
            by logical key (e.g. SceneManager::loadScene("level_1", rt.resources())).
            Pointer (not reference) so callers can null-check when no renderer
            was supplied; resources_ is null in that case.
        
        */

        ResourcesManager* resources() const { return resources_.get(); }

    private:
        IRenderer* renderer_;
        // Owns the texture loader/cache. Built from *renderer_ so it can upload
        // textures through the abstract interface. Declared AFTER renderer_ so
        // it is destroyed FIRST (unique_ptr destroys in reverse order), which
        // guarantees textures are freed while the renderer is still alive.
        std::unique_ptr<ResourcesManager> resources_;

        Clock      clock_;         // measures real time between frames
        Time       time_;          // per-frame state exposed to gameplay
        Color clearColor_{0, 0, 0, 255};

    };
}