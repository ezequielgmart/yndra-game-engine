// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "python_engine.h"

#include <pybind11/embed.h>
#include <cstdlib> 
#include <cstdio>
#include <string>
#include <vector>

namespace py = pybind11;

namespace aurora {

PythonEngine& PythonEngine::instance() {
    static PythonEngine engine;
    return engine;
}

PythonEngine::~PythonEngine() {
    if (initialized_) shutdown();
}

// Signature expanded: now takes the scripts root AND every sub-folder found
// by the recursive scan. The extra folders are added to sys.path so scripts
// can keep doing plain `import BrickSpawner` regardless of the folder they
// live in. Nothing here is hardcoded: the folders come from the engine's scan.
bool PythonEngine::init(const std::string& scriptsDir,
                        const std::vector<std::string>& scriptFolders) {
    /***
    TODO (before distribution): Hardcoded for local validation purposes only.
    ***/

    if (std::getenv("PYTHONHOME") == nullptr) {
        _putenv_s("PYTHONHOME", "C:\\msys64\\mingw64");
    }

    if (initialized_) return true;   // idempotent: already running

    try {
        py::initialize_interpreter();

        // Register the scripts root first (the classic entry point).
        py::module_ sys     = py::module_::import("sys");
        py::object  sysPath = sys.attr("path");
        sysPath.attr("append")(scriptsDir);

        // Then append every discovered sub-folder. Prepend the root once so
        // the ordering is deterministic (root first, then folders found in
        // scan order). We rebuild full paths by simple string concatenation
        // to avoid std::filesystem (MinGW linking quirk, see resource_manager).
        std::string base = scriptsDir;
        if (!base.empty() && base.back() != '/') base += '/';

        for (const std::string& rel : scriptFolders) {
            sysPath.attr("append")(base + rel);
        }

    } catch (const py::error_already_set& e) {
        std::fprintf(stderr, "[PythonEngine] init failed: %s\n", e.what());
        return false;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "[PythonEngine] init failed: %s\n", e.what());
        return false;
    }

    initialized_ = true;
    return true;
}

void PythonEngine::shutdown() {
    if (!initialized_) return;

    try {
        py::finalize_interpreter();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "[PythonEngine] shutdown warning: %s\n", e.what());
    }

    initialized_ = false;
}

} // namespace aurora