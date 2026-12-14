#include "runtime/runtime.h"
#include "scene/scene.h"
// #include "scene/scene_manager.h"     // <-- NEW: aurora::SceneManager

// ------ systems ---------------------
#include "systems/render/SDLRenderer.h"
#include "systems/input/SDLInput.h"


// ------ Singleton ---------------------
#include "world/world.h"



int main(int argc, char* argv[]) {
    (void)argc; (void)argv;

    // TOOD: move w/h to config or project.json file
    const int WIDTH = 800, HEIGHT = 600;

    aurora::World::instance().setDisplay( WIDTH, HEIGHT);

    SDLRenderer renderer;
    if (!renderer.init("Aurora engine", WIDTH, HEIGHT))
        return 1;

    aurora::SDLInput input;

    // (TODO: this should came from a config.json/project.json file with all of the project settings and config) 
    aurora::World::instance().setAssetsRoot(
        "../examples/brick_breakers/assets"); 

    aurora::World::instance().setLevelsRoot(
        "../examples/brick_breakers/levels");
        
    aurora::World::instance().setProjectConfigRoot(
        "../examples/brick_breakers/config");

    // 3) Build the level from JSON instead of the hardcoded builder.
    //    Paths are relative to the working directory of the process
    //    (build/ when launched via build.py). Keep the absolute path here until
    //    an asset-root resolution step exists.
    

    aurora::Runtime runtime{/* IRenderer* */ &renderer};
    
    
    aurora::World::instance().setInput(&input); // <--  inject BEFORE creating objects


    // scene.setInput(&input);        


    // if (runtime.resources()) {
    //     aurora::SceneManager::loadScene("level_1");
    // } else {
    //     // No renderer -> no ResourcesManager -> can't resolve level bytes.
    //     std::fprintf(stderr, "[main] No ResourcesManager; level not loaded.\n");
    // }


    // brick_breakers::buildLevel1(scene);         // <-- now every GameObject gets the input
    runtime.run();

    renderer.shutdown();
    return 0;
}