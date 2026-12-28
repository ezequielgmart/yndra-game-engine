#include "runtime/runtime.h"
#include "scene/scene.h"
  

// ------ systems ---------------------
#include "systems/render/SDLRenderer.h"
#include "systems/input/SDLInput.h"
#include "systems/audio/SDLAudio.h"     


// ------ Singleton ---------------------
#include "world/world.h"
#include "data/resource_manager.h" 
#include <iostream>
#include <string> 

int main(int argc, char* argv[]) {
    (void)argc; (void)argv;
    
    SDLRenderer renderer;
    aurora::SDLAudio audio;     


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

    aurora::World::instance().setAudio(&audio);

    if (!audio.init()) {
        std::fprintf(stderr,
            "[main] audio init failed; continuing without sound.\n");
    }

    aurora::SDLInput input;

    aurora::Runtime runtime{/* IRenderer* */ &renderer};
    
    aurora::World::instance().setInput(&input); // <--  inject BEFORE creating objects

    
    #ifndef AURORA_RELEASE
    std::cout << "[Aurora Engine -> Running]: " << title << '\n';
    #endif


    runtime.run();

    audio.shutdown(); 
    renderer.shutdown();
    
    return 0;
}