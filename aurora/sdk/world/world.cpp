#include "world.h"
#include "scene/scene.h" 
#include "systems/render/SDLRenderer.h"
#include "systems/input/SDLInput.h"
#include <vector>    
#include <iostream>

namespace aurora {

    class GameObject; 
    
    // Defined out-of-line (see world.h). unique_ptr<Scene> is destroyed here,
    // where Scene is a complete type.
    World::~World() = default;

    /* -------- Scene Ownership --------------------------------------

        Creates a fresh owned scene and makes it the active one. replacing the scene is safe: unique_ptr frees the previous one atumatically (RAII), so there is no leak even if createScene is called twice. 
    */
    Scene* World::createScene(const std::string& name) {

        auto scene = std::make_unique<Scene>(name);
        scene->setInput(_input);  
        Scene* raw = scene.get();
        _scenes.push_back(std::move(scene));   
        return raw;
    }


    // ---- World config ------------------------------------------------------
    IInput* World::getInput() const { return _input; }

    bool World::getDebugModeOn() const { return debug_mode_on; }
    bool World::getDevMode() const { return dev_mode; }

    void World::setDebugModeOn(bool value) { debug_mode_on = value; }
    void World::setDevMode(bool value) { dev_mode = value; }

    std::vector<int> World::getDisplay() const { return display; }

    void World::setDisplay(int width, int height) {
        display = {width, height};
    }

    void World::setAssetsRoot(const std::string& root) { assets_root = root; }
    const std::string& World::getAssetsRoot() const { return assets_root; }

    void World::setLevelsRoot(const std::string& root) { levels_root = root; }
    const std::string& World::getLevelsRoot() const { return levels_root; }

    void World::setResourcesManager(ResourcesManager* resources) { _resources = resources; }
    ResourcesManager* World::getResourcesManager() const { return _resources; }

    void World::clearDebugConsole() {
        std::cout << "\033[2J\033[1;1H" << std::flush;
    }

    Scene* World::loadSceneAdditive(const std::string& key) {
        return createScene(key);   // createScene already appends + injects input
    }

    
    const std::vector<std::unique_ptr<Scene>>& World::getScenes() const {
        return _scenes;
    }

    
    Scene* World::getActiveScene() const {
        if (_scenes.empty()) return nullptr;
        return _scenes.back().get();
    }
    
    Scene* World::findSceneByName(const std::string& key) const {
        // Iterate the VECTOR now. `_scene` was a single unique_ptr -> range-for failed.
        for (const auto& scene : _scenes) {
            if (scene && scene->getName() == key) return scene.get();
        }
        return nullptr;
    }
    GameObject* World::createGameObject(Scene* scene, const std::string& name,
                                        float x, float y) {
        // Explicit target: no guessing the active scene. Null-safe.
        if (!scene) return nullptr;
        return scene->createGameObject(name, x, y);
    }

} // end namespace aurora