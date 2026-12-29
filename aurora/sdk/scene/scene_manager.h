// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once

#include <string>

namespace aurora {

class Scene;   // Forward declaration: we only take a reference.
class GameObject; 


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

    /***************************************************************

        instantiatePrefab()

        Creates a GameObject from a PREFAB (a shared, scene-independent
        component template loaded from <assetsRoot>/prefabs/.../<Name>.json)
        at runtime, e.g. from a Python script via
        `aurora.world.instantiate_prefab("Brick", "brick-1", x, y)`.

        Behavior (mirrors the level loader):
          1) Look the prefab up by its SHORT (file-stem) name.
          2) Create the GameObject in the ACTIVE scene with `entityId`.
          3) Attach every component declared by the prefab (including scripts).
          4) The x/y passed here OVERRIDE the prefab's Transform (Unity-style
             Instantiate(prefab, position)).

        Returns a non-owning pointer (the Scene owns the object), or nullptr
        if there is no active scene, the prefab is unknown, or the object
        could not be created. Failures are reported to stderr.

    ****************************************************************/
    static GameObject* instantiatePrefab(const std::string& prefabName,
                                         const std::string& entityId,
                                         float x = 0.0f,
                                         float y = 0.0f);

   private: 
        static bool runScene(Scene* scene, const std::string& key); // runs the scene. Kept private so the "deferred" contract cannot be bypassed by accident from gameplay code.
};

} // namespace aurora