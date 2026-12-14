#pragma once

#include <string>

namespace aurora {

class Scene;   // Forward declaration: we only take a reference.


/*
 * SceneManager
 * ------------
 * Static, stateless entry point to LOAD a level definition (JSON) into a Scene.
 *
 * Design notes:
 *  - Pure translation layer: JSON -> GameObject + Components. It holds NO state,
 *    no singletons of its own, and no gameplay logic. Everything reusable lives
 *    in Scene (creation) and ComponentRegistry (creation by string name).
 *  - The target Scene is ALWAYS the one currently held by World::instance()
 *    (World::getLoadedScene()). game code does: World::instance().loadScene(s);
 *    SceneManager::loadScene("levels/level_1.json");
 *  - Failures are non-fatal and reported to stderr, one message per entity or
 *    component that cannot be loaded. The rest of the level is still built.
 */
class SceneManager {
public:
    SceneManager() = delete; 

    static bool loadScene(const std::string& key);
    static bool loadSceneAdditive(const std::string& key);
    
    static bool hasPendingSceneLoad(); // Returns true if a load was requested. Used by Runtime at a safe point.
    
    /* 
    
        Consumes and executes the pending request. MUST be called only from a safe point in the loop (outside Scene::update / event dispatch).

        Returns false if the load failed (bad key, no ResourcesManager, ...).

    */
    static bool processPendingSceneLoad();

   private: 
        static bool runScene(Scene* scene, const std::string& key); // runs the scene. Kept private so the "deferred" contract cannot be bypassed by accident from gameplay code.
};

} // namespace aurora