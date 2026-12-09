#include "runtime/runtime.h"
#include "scene/scene.h"

#include "src/levels/level1_builder.h"

// ------ systems ---------------------
#include "systems/render/SDLRenderer.h"
#include "systems/input/SDLInput.h"


// ------ Singleton ---------------------
#include "world/world.h"

// ---- libs --------------------------
#include <filesystem>
#include <iostream>
#include <string> 


#include "utils/json_handler.h"

#include <cstdio>


int main(int argc, char* argv[]) {
    (void)argc; (void)argv;

    const int WIDTH = 800, HEIGHT = 600;

    aurora::World::instance().setDisplay( WIDTH, HEIGHT);

    SDLRenderer renderer;
    if (!renderer.init("Aurora engine", WIDTH, HEIGHT))
        return 1;

    aurora::SDLInput input;
    aurora::Scene scene;
    aurora::World::instance().loadScene(scene);


    std::string level_json_file = R"(C:\Users\jerem\Documents\yndra-game-engine\examples\brick_breakers\levels\level_1.json)"; 

    nlohmann::json level_parsed = aurora::JsonFileLoader::load(level_json_file);

    
    std::printf("[level content]\n%s\n", level_parsed.dump(2).c_str());

    scene.setInput(&input);        // <--  inject BEFORE creating objects

    brick_breakers::buildLevel1(scene);         // <-- now every GameObject gets the input

    aurora::Runtime runtime{/* IRenderer* */ &renderer, /* IInput* */ &input};
    runtime.run(scene);

    renderer.shutdown();
    return 0;
}