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
    SceneManager() = delete;   // Static utility: never instantiated.

    // Reads `json_path`, parses it with the engine's JsonFileLoader and builds
    // every entity into the Scene currently registered in World.
    //
    // Returns true  -> the file parsed and at least the scene was found.
    // Returns false -> file missing / malformed / no Scene loaded in World
    //                  (a diagnostic is printed to stderr in all cases).
    //
    // PRECONDITION: World::instance().loadScene(scene) was called first, and
    // Scene::setInput() was already set, because the Scene injects the input
    // pointer into every GameObject AT CREATION TIME.
    static bool loadScene(const std::string& json_path);
};

} // namespace aurora