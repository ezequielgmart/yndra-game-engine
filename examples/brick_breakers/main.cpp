#include "runtime/runtime.h"
#include "scene/scene.h"
#include "scene/scene_manager.h"     // <-- NEW: aurora::SceneManager

// ------ systems ---------------------
#include "systems/render/SDLRenderer.h"
#include "systems/input/SDLInput.h"


// ------ Singleton ---------------------
#include "world/world.h"



int main(int argc, char* argv[]) {
    (void)argc; (void)argv;

    const int WIDTH = 800, HEIGHT = 600;

    aurora::World::instance().setDisplay( WIDTH, HEIGHT);

    SDLRenderer renderer;
    if (!renderer.init("Aurora engine", WIDTH, HEIGHT))
        return 1;

    aurora::SDLInput input;
    aurora::Scene scene;
    aurora::World::instance().loadScene(scene); // load an empty scene 

    // (TODO: this should came from a config.json/project.json file with all of the project settings and config) 
    aurora::World::instance().setAssetsRoot(
        "../examples/brick_breakers/assets"); 

    // 3) Build the level from JSON instead of the hardcoded builder.
    //    Paths are relative to the working directory of the process
    //    (build/ when launched via build.py). Keep the absolute path here until
    //    an asset-root resolution step exists.
    
    // TODO: work in a project config file with all project data including all the levels available and which one should be the first level available. 
    const std::string level_json_file =
        R"(C:\Users\jerem\Documents\yndra-game-engine\examples\brick_breakers\levels\level_1.json)";

    aurora::SceneManager::loadScene(level_json_file);


    scene.setInput(&input);        // <--  inject BEFORE creating objects

    // brick_breakers::buildLevel1(scene);         // <-- now every GameObject gets the input

    // SceneManager:loadScene

    aurora::Runtime runtime{/* IRenderer* */ &renderer, /* IInput* */ &input};

    runtime.run(scene);

    renderer.shutdown();
    return 0;
}