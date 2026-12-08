#include "world.h"
#include "scene/scene.h"  
#include <vector> 

namespace aurora {
    class GameObject; 
    
    void World::loadScene(Scene& scene) {
        _scene = &scene;
    }

    Scene* World::getLoadedScene() const {
        return _scene;
    }

   
    
    bool World::getDebugModeOn() const { return debug_mode_on;  }

    void World::setDebugModeOn(bool value){ debug_mode_on = value; }
    
    std::vector<int> World::getDisplay() const { return display;  }

    void World::setDisplay(int width, int height) {
        display = {width, height};
    }

    GameObject* World::createGameObject(const std::string& name, float x, float y) {
        if (!_scene) return nullptr;             // no scene loaded yet
        return _scene->createGameObject(name, x, y);
    }
} // namespace aurora