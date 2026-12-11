#include "runtime.h"
#include "systems/render/IRenderer.h"
#include "systems/input/IInput.h"
#include "scene/scene.h"
#include "systems/render/render.h"
#include "data/resource_manager.h"
#include "world/world.h"

namespace aurora {

    Runtime::Runtime(IRenderer* renderer, IInput* input)
        : renderer_(renderer), input_(input) {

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
    

    void Runtime::run(Scene& scene) {

        if (!renderer_ || !input_ || !resources_) return;

        /*
        
            Propagate the input to the Scene AND to every object already created. This makes injection order-independent: whether objects are created before or after this call, they all receive a valid IInput pointer.

        */


        scene.forEachObject([this](GameObject* obj) {
            if (obj) obj->setInput(input_);
        });

        /*

            NEW: hand the input to the Scene once. From here on, every GameObject
            created through scene.createGameObject() gets it injected automatically,
            so behaviours can read input with gameObject()->getInput().
        
        */

        scene.setInput(input_);



        RenderSystem renderSystem;   // stateless; reused every frame
            
        /* 
        
            Cap the frame delta: after a breakpoint or a stalled frame an unbounded dt makes behaviors teleport. Clamping here keeps the simulation sane.
        */
        constexpr float kMaxDt = 0.25f;   // 250 ms

        /*
            FIXED timestep: physics always advances by exactly this amount. 1/120 s = constant, framerate independent. To simulate faster/slower, change this value, NOT the number of steps.
            
        */
        constexpr float kFixedDt = 1.0f / 120.0f;

            
        // Real time accumulated since the last fixed step. Fractional time that
        // does not fill a whole step stays here for the next frame.
        float accumulator = 0.0f;

        bool running = true;

        // Edge-detection state: remembers whether Escape was down on the previous
        // frame. isKeyDown() stays true while the key is HELD, so without this the
        // toggle would flip many times per second. We only act on the false->true
        // transition (the moment the key is just pressed).
        bool escapeWasDown = false;

        while (running) {

            running = renderer_->pumpEvents(*input_);
            
            // ---- DEBUG TOGGLE (edge-triggered, single flip) ----------------
            const bool escapeDown = input_->isKeyDown(Key::Escape);

            if (escapeDown && !escapeWasDown) {
                // Single inversion: read current value, flip it, store it once.
                // NOT two if-statements — those re-evaluate the value after the
                // first setter runs and cancel each other out (always ends ON).
                aurora::World::instance().setDebugModeOn(!aurora::World::instance().getDebugModeOn());

                if (!aurora::World::instance().getDebugModeOn()){

                    std::printf("[runtime -> log ] debug mode off \n");

                } else { 
                    
                    std::printf("[runtime -> log ] debug mode on \n");

                }
            }

            escapeWasDown = escapeDown;
        // -------------------------------------------------------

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
                scene.fixedUpdate(kFixedDt);
                accumulator -= kFixedDt;
            }

            // Here, remove/destroyed each game obj with destroy== true
            scene.flushDestroyRequests();     

            // ---- PER-FRAME PHASE: input, gameplay decisions, state that follows
            //      real time. Runs exactly once. ----
            time_.beginFrame(frameDelta, /*paused=*/false);
            scene.update(time_.delta());

            // ---- RENDER ----
            renderer_->beginFrame();
            renderer_->clear(Color{ 0, 0, 0, 255 });



            renderSystem.draw(scene, *renderer_, *resources_);

            // ---- conditional render for colliders and other stuff 
            if (aurora::World::instance().getDebugModeOn()) renderSystem.drawColliders(scene, *renderer_);

            // -- frame end
            renderer_->endFrame();
            }
        }


} // namespace aurora