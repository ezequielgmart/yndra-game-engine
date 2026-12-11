#include "world.h"
#include "scene/scene.h" 
#include <vector> 
#include <iostream>

namespace aurora {
    class GameObject; 
    
    void World::loadScene(Scene& scene) {
        _scene = &scene;
    }

    Scene* World::getLoadedScene() const {
        return _scene;
    }
    
    bool World::getDebugModeOn() const { return debug_mode_on;  }
    bool World::getDevMode() const { return dev_mode;  }

    void World::setDebugModeOn(bool value){ debug_mode_on = value; }
    void World::setDevMode(bool value){ dev_mode = value; }
    
    std::vector<int> World::getDisplay() const { return display;  }

    void World::setDisplay(int width, int height) {
        display = {width, height};
    }

    
    void World::setAssetsRoot(const std::string& root) { assets_root = root; }
    const std::string& World::getAssetsRoot() const { return assets_root; }
    
    void World::setLevelsRoot(const std::string& root) { levels_root = root; }
    
    const std::string& World::getLevelsRoot() const { return levels_root; }

    
    void World::setResourcesManager(ResourcesManager* resources) { _resources = resources; }
    ResourcesManager* World::getResourcesManager() const { return _resources; }

    void World::clearDebugConsole(){

        // ANSI: ESC[2J = erase whole screen, ESC[1;1H = move cursor to home.
        // std::flush forces the sequence out NOW instead of waiting for the buffer,
        // so it is not emitted after (and thus erased by) later output.
        std::cout << "\033[2J\033[1;1H" << std::flush;
    }
    GameObject* World::createGameObject(const std::string& name, float x, float y) {
        if (!_scene) return nullptr;             // no scene loaded yet
        return _scene->createGameObject(name, x, y);
    }
} // namespace aurora