// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "runtime/bootstrap.h"

// Concrete backends: the bootstrap is the only place that instantiates them.
#include "systems/render/SDLRenderer.h"
#include "systems/input/SDLInput.h"
#include "systems/audio/SDLAudio.h"
#include "systems/render/render_types.h"          // Color full definition

#include "runtime/runtime.h"
#include "world/world.h"
#include "data/resource_manager.h"
#include "utils/path_utils.h"

#include <cstdio>
#include <string>

// ---------------------------------------------------------------------------
// Dev fallback: a compile-time macro injected by CMake in dev/Debug builds.
// Its value is a path *relative to the repo root* (e.g.
// "examples/brick_breakers/config"). It is NOT defined in Release builds, so
// the distributed executable only ever looks next to itself (see
// resolveConfigRoot below). This removes the previous hard-coded literal
// "../examples/brick_breakers/config" from the game source.
// ---------------------------------------------------------------------------
#ifdef AURORA_DEV_CONFIG_DIR
#  define AURORA_HAS_DEV_CONFIG_DIR 1
#endif

namespace aurora {

namespace {

// Joins two path segments with '/', keeping a single separator.
std::string joinPath(const std::string& base, const std::string& child) {
    if (base.empty()) return child;
    if (base.back() == '/') return base + child;
    return base + "/" + child;
}

// True if the file can be opened for reading (portable; no <filesystem>).
bool fileExists(const std::string& path) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::fclose(f);
    return true;
}

// Resolves the "config" root that contains project.json.
//
// Order (first existing wins):
//   0) opts.configRoot                     -> caller override
//   1) <exeDir>/config                     -> self-contained dist/ layout
//   2) ./config                            -> run from the project folder
//   3) AURORA_DEV_CONFIG_DIR (dev builds)  -> macro set by CMake
//
// The old hard-coded brick_breakers path is gone; the macro carries the
// correct per-game path in dev builds and does not exist in Release.
std::string resolveConfigRoot(const BootstrapOptions& opts) {
    if (!opts.configRoot.empty()) return opts.configRoot;

    const std::string exeDir = executableDir();
    if (!exeDir.empty()) {
        const std::string candidate = joinPath(exeDir, "config");
        if (fileExists(joinPath(candidate, "project.json"))) return candidate;
    }

    if (fileExists("config/project.json")) {
        return "config";
    }

#ifdef AURORA_HAS_DEV_CONFIG_DIR
    return AURORA_DEV_CONFIG_DIR;
#else
    // Release builds: no dev fallback. main() below will fail cleanly if
    // project.json cannot be found, which is the intended behavior.
    return "";
#endif
}

} // namespace

int BootstrapRun(const BootstrapOptions& opts) {
    // -----------------------------------------------------------------------
    // 1) Pick the config root and inject it into the World singleton.
    // -----------------------------------------------------------------------
    const std::string configRoot = resolveConfigRoot(opts);
    World::instance().setProjectConfigRoot(configRoot);

    // -----------------------------------------------------------------------
    // 2) Create the concrete backends. They must live for the full run().
    // -----------------------------------------------------------------------
    SDLRenderer renderer;
    SDLAudio    audio;
    SDLInput    input;

    // -----------------------------------------------------------------------
    // 3) Load project.json early: the window size and title depend on it.
    //    If the caller passed explicit width/height/title in opts, those win.
    // -----------------------------------------------------------------------
    ProjectConfigData cfg;
    {
        // A throwaway ResourcesManager is needed because loadProjectConfig
        // is a member that needs a valid renderer reference (it uploads
        // textures later). One is created and discarded; Runtime will own
        // its own when it runs.
        ResourcesManager earlyResources(renderer);
        if (!earlyResources.loadProjectConfig(cfg)) {
            std::fprintf(stderr,
                "[bootstrap] project.json could not be loaded; using World defaults.\n");
        } else {
            World::instance().applyProjectConfig(cfg);
        }
    }

    // Resolve effective window geometry: opts > project.json > engine default.
    int width  = opts.width;
    int height = opts.height;
    if (width <= 0 || height <= 0) {
        const std::vector<int> display = World::instance().getDisplay();
        if (display.size() == 2 && display[0] > 0 && display[1] > 0) {
            width  = (width  > 0) ? width  : display[0];
            height = (height > 0) ? height : display[1];
        } else {
            width  = (width  > 0) ? width  : 800;
            height = (height > 0) ? height : 600;
        }
    }

    // Same for the window title.
    std::string title = opts.title;
    if (title.empty()) title = World::instance().getProjectName();

    // Optional boot scene override.
    if (!opts.bootSceneKey.empty()) {
        // NOTE: World does not currently expose a setter for the boot scene;
        // this call is a placeholder for the moment the setter is added.
        // World::instance().setGameSceneBootKey(opts.bootSceneKey);
    }

    // -----------------------------------------------------------------------
    // 4) Init renderer, audio, input. Fail fast if the renderer cannot start:
    //    without a window nothing else can run.
    // -----------------------------------------------------------------------
    if (!renderer.init(title.c_str(), width, height)) {
        return 1;
    }

    World::instance().setAudio(&audio);
    if (!audio.init()) {
        std::fprintf(stderr,
            "[bootstrap] audio init failed; continuing without sound.\n");
    }

    // Input is injected BEFORE the Runtime so components created during the
    // first scene load already see a valid input pointer (safety net in run()).
    World::instance().setInput(&input);

    // -----------------------------------------------------------------------
    // 5) Run the engine loop. Clear color is forwarded to the Runtime so the
    //    loop no longer hard-codes {0,0,0,255}.
    // -----------------------------------------------------------------------
    Runtime runtime{&renderer, opts.clearColor};

#ifndef AURORA_RELEASE
    std::fprintf(stderr, "[Aurora Engine -> Running]: %s\n", title.c_str());
#endif

    runtime.run();

    // -----------------------------------------------------------------------
    // 6) Teardown in the safe order: audio + renderer. Runtime's destructor
    //    already shuts Python down and clears GPU resources before we get here.
    // -----------------------------------------------------------------------
    audio.shutdown();
    renderer.shutdown();

    return 0;
}

} // namespace aurora