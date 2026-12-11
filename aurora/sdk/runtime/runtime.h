#pragma once

#include <memory>                 // NEW: required for std::unique_ptr below

#include "clock/clock.h"
#include "clock/time.h"

namespace aurora {
    class IRenderer;   // now aurora::IRenderer
    class IInput;
    class Scene;

    class ResourcesManager;   // NEW: forward declaration

    // Owns the main loop. Drives any Scene generically: pump input, update,
    // render, present. It knows NOTHING about brick_breakers.
    class Runtime {
    public:
        Runtime(IRenderer* renderer, IInput* input);
        ~Runtime();
        void run(Scene& scene);   // blocks until the user quits


        /*

            NEW: exposes the owned manager so game code can load levels/assets
            by logical key (e.g. SceneManager::loadScene("level_1", rt.resources())).
            Pointer (not reference) so callers can null-check when no renderer
            was supplied; resources_ is null in that case.
        
        */

        ResourcesManager* resources() const { return resources_.get(); }

    private:
        IRenderer* renderer_;
        IInput*    input_;
        // Owns the texture loader/cache. Built from *renderer_ so it can upload
        // textures through the abstract interface. Declared AFTER renderer_ so
        // it is destroyed FIRST (unique_ptr destroys in reverse order), which
        // guarantees textures are freed while the renderer is still alive.
        std::unique_ptr<ResourcesManager> resources_;

        Clock      clock_;         // measures real time between frames
        Time       time_;          // per-frame state exposed to gameplay

    };
}