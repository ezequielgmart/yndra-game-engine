// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once

#include <string> 
#include <vector>
#include <memory>    
#include <cstdint> 
#include <unordered_map> 
#include <nlohmann/json.hpp>  

#include "components/colliders/layer.h" 
#include "scene/scene.h" 



struct ProjectConfigData {
    std::string project_name;
    int width = 0;
    int height = 0;
    std::string game_scene_boot;
    std::string assets_root = "assets";
    std::string levels_root = "levels";
    std::string config_root = "config";

};

namespace aurora {

    // forward declaration (ref only)
    class Scene;        
    class GameObject;  
    class ResourcesManager; 
    class IInput; 
    class IAudio;            
    class AudioManager;      
    class World {

    public:

        static World& instance() {
            static World w;
            return w;
        }

        World(const World&)            = delete;
        World& operator=(const World&) = delete;
        World(World&&)                 = delete;
        World& operator=(World&&)      = delete;

        ~World();

        /* ---- Scene ownership --------------------------------------
        
            World is the OWNER of the active scene. This single call creates, registers and owns the scene, so callers can never leave World with a dangling or uninitialised pointer. The previous Scene& instance lived on the caller's stack; that is what caused the dangling pointer when SceneManager tried to "create" a scene it did not own.

        */

        Scene* createScene(const std::string& key = "default");
        

        /*
        
        Convenience: create a NEW empty scene on top of the existing ones and
         make it active. Returns a non-owning pointer owned by World.
         NOTE: this only creates the scene container; the actual level JSON is
         loaded by SceneManager::loadSceneAdditive(key) at a safe point.

        */

        Scene* loadSceneAdditive(const std::string& key = "default");

        // Enable/disable collision between two layers (applied both ways).
        void setLayerCollision(Layer a, Layer b, bool enabled);

        // Query: may a collider on layer `a` collide with one on layer `b`?
        bool layersCollide(Layer a, Layer b) const;

        // Reset the whole matrix to "everything collides" (default state).
        void resetLayerMatrixAllOn();

        // setters
        void loadScene(Scene* scene);  
        void setDebugModeOn(bool value); 
        void setDevMode(bool value); 
        void setDisplay(int width, int height); 
        void setAssetsRoot(const std::string& root); 
        void setLevelsRoot(const std::string& root);  
        void setProjectConfigRoot(const std::string& root);  
        void setInput(IInput* input) { _input = input; }
        void setAudio(IAudio* audio);      
        void setResourcesManager(ResourcesManager* resources);     

        // --- Config-driven setters ---
        void setProjectName(const std::string& name);
        void setGameSceneBootKey(const std::string& key);

        // --- Config-driven getters ---
        const std::string& getProjectName() const;
        const std::string& getGameSceneBootKey() const;


        void clearDebugConsole(); 

        
        // getters       
        const std::vector<std::unique_ptr<Scene>>& getScenes() const;
        
        // --- One-shot helper (loader parses project.json into ProjectConfigData, then calls this) ---
        void applyProjectConfig(const ProjectConfigData& cfg);

        Scene* getActiveScene() const;
        Scene* findSceneByName(const std::string& key) const;

        IInput* getInput() const;    
        AudioManager* getAudioManager() const;  
        bool getDebugModeOn() const;      
        bool getDevMode() const;
        std::vector<int> getDisplay() const;
        const std::string& getAssetsRoot() const;  
        const std::string& getLevelsRoot() const; 
        const std::string& getProjectConfigRoot() const; 
        ResourcesManager* getResourcesManager() const;    

        
        void setValue(const std::string& key, const nlohmann::json& value);
        nlohmann::json getValue(const std::string& key) const; 
        bool hasValue(const std::string& key) const;
        void removeValue(const std::string& key);
        void clearValues();

        GameObject* createGameObject(Scene* scene, const std::string& name,
                                     float x = 0.0f, float y = 0.0f);
        
    private:

        World();

        std::vector<std::unique_ptr<Scene>> _scenes; 

        IInput* _input = nullptr;  
        IAudio* _audio = nullptr;  
        bool debug_mode_on = false;
        bool dev_mode = true;
        
        /* project config info from the project json */
        std::string assets_root = "assets";
        std::string levels_root = "levels";
        std::string project_config_root = "config";
        std::string project_name = "Aurora engine"; 
        std::string game_scene_boot_key = "bootstrap";
        std::vector<int> display = {0, 0};

        ResourcesManager* _resources = nullptr;  // borrowed (Runtime-owned)
        std::unique_ptr<AudioManager> _audio_manager;
        
        // Bitmask per layer: bit b set in mask_[a] <=> a collides with b.
        std::uint32_t layer_mask_[static_cast<std::size_t>(Layer::Count)] {};

        // Global key/value store. Ordered map is not needed (lookup only).
        std::unordered_map<std::string, nlohmann::json> values_;

    };

} // namespace aurora