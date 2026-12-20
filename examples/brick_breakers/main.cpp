#include "runtime/runtime.h"
#include "scene/scene.h"
// #include "scene/scene_manager.h"     // <-- NEW: aurora::SceneManager

// ------ systems ---------------------
#include "systems/render/SDLRenderer.h"
#include "systems/input/SDLInput.h"


// ------ Singleton ---------------------
#include "world/world.h"
#include "data/resource_manager.h" 
#include <iostream>
#include <string> 

int main(int argc, char* argv[]) {
    (void)argc; (void)argv;
    
    SDLRenderer renderer;



    aurora::World::instance().setProjectConfigRoot(
        "../examples/brick_breakers/config");

    ProjectConfigData cfg;
    {
        aurora::ResourcesManager earlyResources(renderer);
        if (!earlyResources.loadProjectConfig(cfg)) {
            std::fprintf(stderr,
                "[main] project.json could not be loaded; using World defaults.\n");
        } else {
            aurora::World::instance().applyProjectConfig(cfg);
        }
    }

    const std::vector<int> display = aurora::World::instance().getDisplay();
    const int WIDTH  = (display.size() == 2 && display[0] > 0) ? display[0] : 800;
    const int HEIGHT = (display.size() == 2 && display[1] > 0) ? display[1] : 600;

    const std::string title = aurora::World::instance().getProjectName();

    if (!renderer.init(title.c_str(), WIDTH, HEIGHT))
        return 1;

    aurora::SDLInput input;

    aurora::Runtime runtime{/* IRenderer* */ &renderer};
    
    aurora::World::instance().setInput(&input); // <--  inject BEFORE creating objects

    
    std::cout << "[Aurora Engine -> Running]: " << title << '\n';


    runtime.run();

    renderer.shutdown();
    return 0;
}