// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "runtime.h"

#include "world/world.h"
#include "world/event_registry.h" 

#include "scene/scene.h"
#include "scene/scene_manager.h"

#include "data/resource_manager.h"

#include "systems/render/IRenderer.h"
#include "systems/input/IInput.h"
#include "systems/render/render.h"
#include "systems/render/SDLRenderer.h"
#include "systems/input/SDLInput.h"
#include "systems/physics/basic_physics.h" 

#include "scripting/python_engine.h"

#include <cstdio>  
#include <print>


namespace aurora {

    Runtime::Runtime(IRenderer* renderer, Color clearColor)
        : renderer_(renderer), clearColor_(clearColor) {

        // Build the manager once. It needs the renderer to upload textures.
        // Guard against a null renderer: leave resources_ null and bail in run().
        if (renderer_) {
            resources_ = std::make_unique<ResourcesManager>(*renderer_);
        }

        
        World::instance().setResourcesManager(resources_.get());
    }
    
    Runtime::~Runtime() {
        PythonEngine::instance().shutdown();
        World::instance().setResourcesManager(nullptr);
        // Free GPU textures while the renderer is still alive, then release
        // the manager. This keeps the destruction order safe.
        if (resources_) {
            resources_->clear();
        }
    }
        


    void Runtime::run() {

        if (!renderer_ || !resources_) return;

        /* -----------------------------------------------------------------
           1) LOAD & APPLY PROJECT CONFIG (project.json)
           Parses project.json into a ProjectConfigData and hands the slice
           that World owns (name, display, boot key, asset/level roots).
           If it fails, World keeps its built-in defaults.
        ------------------------------------------------------------------ */
        ProjectConfigData cfg;
        
        #ifndef AURORA_RELEASE
        if (!resources_->loadProjectConfig(cfg)) {
            std::fprintf(stderr, "[runtime] project.json could not be parsed; using defaults.\n");
        } else {
            World::instance().applyProjectConfig(cfg);
        }

        if (!resources_->loadEventRegistry()) {
            std::fprintf(stderr, "[runtime] Event registry could not be loaded.\n");
        }
        #else
        // In Release we still need to apply the config, just without logging errors.
        if (resources_->loadProjectConfig(cfg)) {
            World::instance().applyProjectConfig(cfg);
        }
        resources_->loadEventRegistry();
        #endif

        /* --------------------------------------
            
            PYTHON ENGINE 

            Start Python BEFORE any scene is built: the first loadScene() creates
            entities and those may carry ScriptBehaviour components that import
            their module immediately.
            The scripts live under <assetsRoot>/scripts (no separate World variable).

        -------------------------------------------   */
        {
            ResourcesManager* res = World::instance().getResourcesManager();
            const std::string scriptsDir = World::instance().getAssetsRoot() + "/scripts";

            // Populate the script scan first so getScriptFolders() is ready.
            // (getScriptNames() also regenerates scripts_index.json.)
            std::vector<std::string> folders;
            if (res) {
                res->scanAssets();
                folders = res->getScriptFolders();
            }

            if (!PythonEngine::instance().init(scriptsDir, folders)) {
                std::fprintf(stderr,
                    "[runtime] Python could not start; scripts will be unavailable.\n");
                // Not fatal: the game still runs, ScriptBehaviours simply stay inert.
            }
        }

        /* --------------------------------------
         Load the level FIRST. This is what actually sets the scene 
        -------------------------------------------   */

        // Initial scene creation stays here; the first real load is requested below.
        Scene* scene = World::instance().createScene(World::instance().getGameSceneBootKey());
        if (!scene) return;
        

        aurora::SceneManager::loadScene(World::instance().getGameSceneBootKey());   // records request
        aurora::SceneManager::processPendingSceneLoad(); // apply once at startup


        RenderSystem renderSystem;

        // ONE physics world for the whole game (all scenes share it).
        // Owned locally by the loop: nothing outside needs to reach it yet.
        BasicPhysicsSystem physicsSystem;

        constexpr float kMaxDt   = 0.25f;
        constexpr float kFixedDt = 1.0f / 120.0f;
        float accumulator = 0.0f;

        bool running = true;
        bool escapeWasDown = false;

        

        while (running) {

            IInput* _input = World::instance().getInput();
            running = renderer_->pumpEvents(*_input);
            
            #ifndef AURORA_RELEASE
            // ---- DEBUG TOGGLE (edge-triggered, single flip) ----------------
            // Debug-only: toggles the collider overlay. Compiled out in Release.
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
            #endif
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

                // 1) Integration: EVERY scene integrates its Body2D velocities.
                for (const auto& s : scenes) s->fixedUpdate(kFixedDt);

                // 2) Global collision: ONE physics world sees ALL scenes at once.
                //    Local vector<Scene*> so step() can take non-const pointers.
                std::vector<Scene*> scenePtrs;

                scenePtrs.reserve(scenes.size());

                for (const auto& s : scenes) scenePtrs.push_back(s.get());
                
                physicsSystem.step(scenePtrs);

                accumulator -= kFixedDt;
            }

            // ---- DESTROY SWEEP: ALL scenes ----
            for (const auto& s : scenes) s->flushDestroyRequests(); 

            // ---- SAFE POINT: apply pending load ----------------------------
            aurora::SceneManager::processPendingSceneLoad();

            // ---- PER-FRAME PHASE -------------------------------------------
            time_.beginFrame(frameDelta, /*paused=*/false);
            for (const auto& s : scenes) s->update(time_.delta());

            // ---- RENDER: ALL scenes (E) ----
            renderer_->beginFrame();
            renderer_->clear(clearColor_);

            for (const auto& s : scenes) renderSystem.draw(s.get(), *renderer_, *resources_);

            #ifndef AURORA_RELEASE
            // ---- conditional render for colliders and other stuff
            // Debug-only overlay; compiled out in Release.
            if (aurora::World::instance().getDebugModeOn()) {
                for (const auto& s : scenes) renderSystem.drawColliders(s.get(), *renderer_);
            }
            #endif

            // -- frame end
            renderer_->endFrame();
            }
    }


} // namespace aurora