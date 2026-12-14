#include "runtime.h"
#include "systems/render/IRenderer.h"
#include "systems/input/IInput.h"
#include "scene/scene.h"

#include "systems/render/render.h"
#include "systems/render/SDLRenderer.h"
#include "systems/input/SDLInput.h"

#include "scene/scene_manager.h"
#include "data/resource_manager.h"
#include "world/world.h"

namespace aurora {

    Runtime::Runtime(IRenderer* renderer)
        : renderer_(renderer) {

        // Build the manager once. It needs the renderer to upload textures.
        // Guard against a null renderer: leave resources_ null and bail in run().
        if (renderer_) {
            resources_ = std::make_unique<ResourcesManager>(*renderer_);
        }

        
        World::instance().setResourcesManager(resources_.get());
    }
    
    Runtime::~Runtime() {
        
        World::instance().setResourcesManager(nullptr);
        
        // Free GPU textures while the renderer is still alive, then release
        // the manager. This keeps the destruction order safe.
        if (resources_) {
            resources_->clear();
        }
    }
    


    void Runtime::run() {

        if (!renderer_ || !resources_) return;

        /* --------------------------------------
         Load the level FIRST. This is what actually sets the scene 
        -------------------------------------------   */
        
        // Initial scene creation stays here; the first real load is requested below.
        Scene* scene = World::instance().createScene("bootstrap");
        if (!scene) return;
        

        aurora::SceneManager::loadScene("bootstrap");   // records request
        aurora::SceneManager::processPendingSceneLoad(); // apply once at startup


        RenderSystem renderSystem;

        constexpr float kMaxDt   = 0.25f;
        constexpr float kFixedDt = 1.0f / 120.0f;
        float accumulator = 0.0f;

        bool running = true;
        bool escapeWasDown = false;

        while (running) {

            IInput* _input = World::instance().getInput();
            running = renderer_->pumpEvents(*_input);
            
            // ---- DEBUG TOGGLE (edge-triggered, single flip) ----------------
            const bool escapeDown = _input->isKeyDown(Key::Escape);

            if (escapeDown && !escapeWasDown) {
                aurora::World::instance().setDebugModeOn(!aurora::World::instance().getDebugModeOn());
                if (!aurora::World::instance().getDebugModeOn()){
                    std::printf("[runtime -> log ] debug mode off \n");
                } else { 
                    std::printf("[runtime -> log ] debug mode on \n");
                }
            }

            escapeWasDown = escapeDown;
        // -------------------------------------------------------

        
            const auto& scenes = World::instance().getScenes();
            
            // Safety net (C): every scene has the current input injected.
            for (const auto& s : scenes) s->setInput(_input);

            // Real time elapsed since the previous frame, clamped.
            float frameDelta = clock_.tick();

            if (frameDelta > kMaxDt) frameDelta = kMaxDt;

            /* 
                ---- FIXED PHASE: run physics in constant steps ---------

                0, 1, 2, ... steps per frame depending on framerate, but EVERY step
                is the same kFixedDt, so behavior is identical across machines.
                
                ---------------------------------------------------------
            */

            accumulator += frameDelta;

            while (accumulator >= kFixedDt) {
                for (const auto& s : scenes) s->fixedUpdate(kFixedDt);
                accumulator -= kFixedDt;
            }


            // ---- DESTROY SWEEP: ALL scenes ----
            for (const auto& s : scenes) s->flushDestroyRequests(); 

            /***********************************************************************

                SAFE POINT #2: apply any level load requested during the previous
                update/event/collision dispatch. Doing it here means gameplay code
                never has to worry about WHEN calling loadScene is safe.

            ***********************************************************************/
            aurora::SceneManager::processPendingSceneLoad();

            // ---- PER-FRAME PHASE: ALL scenes (E) ----
            time_.beginFrame(frameDelta, /*paused=*/false);
            for (const auto& s : scenes) s->update(time_.delta());

            // ---- RENDER: ALL scenes (E) ----
            renderer_->beginFrame();
            renderer_->clear(Color{ 0, 0, 0, 255 });

            for (const auto& s : scenes) renderSystem.draw(s.get(), *renderer_, *resources_);

            // ---- conditional render for colliders and other stuff 
            if (aurora::World::instance().getDebugModeOn()) {
                for (const auto& s : scenes) renderSystem.drawColliders(s.get(), *renderer_);
            }

            // -- frame end
            renderer_->endFrame();
            }
    }


} // namespace aurora