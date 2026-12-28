#include "runtime/runtime.h"
#include "scene/scene.h"
  

// ------ systems ---------------------
#include "systems/render/SDLRenderer.h"
#include "systems/input/SDLInput.h"
#include "systems/audio/SDLAudio.h"     


// ------ Singleton ---------------------
#include "world/world.h"
#include "data/resource_manager.h" 



// ---- utils ------------------------------
#include "utils/path_utils.h"      
#include <cstdio>    
#include <iostream>
#include <string> 

namespace {

    // Joins two path segments with '/', keeping exactly one separator.
    std::string joinPath(const std::string& base, const std::string& child) {
        if (base.empty()) return child;
        if (base.back() == '/') return base + child;
        return base + "/" + child;
    }

    // True if the file can be opened for reading (portable, no <filesystem>).
    bool fileExists(const std::string& path) {
        std::FILE* f = std::fopen(path.c_str(), "rb");
        if (!f) return false;
        std::fclose(f);
        return true;
    }

    // Resolves the "config" root that contains project.json.
    //
    // Order (first existing wins):
    //   1) <exeDir>/config            -> self-contained dist/ layout.
    //   2) ./config                   -> run from the project folder.
    //   3) ../examples/brick_breakers/config -> dev fallback when the exe
    //      lives in build/ or dist/ (matches `python main.py --run`).
    //
    // This removes the previous hard dependency on the CWD: the engine now
    // finds project.json relative to the exe, so moving dist/ anywhere works.
    std::string resolveProjectConfigRoot() {
        const std::string exeDir = aurora::executableDir();

        if (!exeDir.empty()) {
            const std::string candidate = joinPath(exeDir, "config");
            if (fileExists(joinPath(candidate, "project.json"))) return candidate;
        }

        if (fileExists("config/project.json")) {
            return "config";
        }

        // Dev fallback (unchanged behaviour for the current build/run flow).
        return "../examples/brick_breakers/config";
    }

} // namespace


int main(int argc, char* argv[]) {
    (void)argc; (void)argv;
    
    SDLRenderer renderer;
    aurora::SDLAudio audio;     

    // Resolve the config root relative to the executable (not the CWD).
    aurora::World::instance().setProjectConfigRoot(resolveProjectConfigRoot());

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