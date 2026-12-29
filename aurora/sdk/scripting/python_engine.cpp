// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "python_engine.h"

#include <pybind11/embed.h>
#include <cstdlib> 
#include <cstdio>
#include <string>
#include <vector>


#include "utils/path_utils.h" 

// Win32 dir-existence check (avoids the MinGW <filesystem> link quirk).
#ifdef _WIN32
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>
#endif


namespace py = pybind11;

namespace aurora {

namespace {

    // Joins two path segments with '/', keeping exactly one separator.
    std::string joinPath(const std::string& base, const std::string& child) {
        if (base.empty()) return child;
        if (base.back() == '/') return base + child;
        return base + "/" + child;
    }

    // True if the path exists and is a directory. No <filesystem> (MinGW quirk).
    bool dirExists(const std::string& path) {
#ifdef _WIN32
        if (path.empty()) return false;
        const DWORD attrs = GetFileAttributesA(path.c_str());
        return (attrs != INVALID_FILE_ATTRIBUTES) &&
               (attrs & FILE_ATTRIBUTE_DIRECTORY);
#else
        (void)path;
        return false;
#endif
    }


    void ensurePythonHome() {
        const std::string exeDir = executableDir();

    #ifdef AURORA_RELEASE
        // In a shipped build, the bundled stdlib always wins: it is guaranteed
        // to match the embedded interpreter version. An external PYTHONHOME or
        // a Python on PATH could be a different version and cause crashes.
        if (!exeDir.empty()) {
            const std::string bundled = joinPath(exeDir, "python");
            if (dirExists(bundled)) {
                _putenv_s("PYTHONHOME", bundled.c_str());
                return;
            }
        }
    #endif

            if (std::getenv("PYTHONHOME") != nullptr) return;   // (1) respect caller

            if (!exeDir.empty()) {
                const std::string bundled = joinPath(exeDir, "python");
                if (dirExists(bundled)) {                        // (2) bundled stdlib
                    _putenv_s("PYTHONHOME", bundled.c_str());
                    return;
                }
            }

            if (dirExists("C:\\msys64\\mingw64")) {              // (3) dev fallback
                _putenv_s("PYTHONHOME", "C:\\msys64\\mingw64");
            }
            // Else: do nothing -> the embedded Python resolves its own stdlib.
        }
    // end anonm namespace
    }

PythonEngine& PythonEngine::instance() {
    static PythonEngine engine;
    return engine;
}

PythonEngine::~PythonEngine() {
    if (initialized_) shutdown();
}

bool PythonEngine::init(const std::string& scriptsDir,
                            const std::vector<std::string>& scriptFolders) {
        // Configure PYTHONHOME without a hard-coded absolute path
        // (see ensurePythonHome for the resolution order).
        ensurePythonHome();

        if (initialized_) return true;     // idempotent: already running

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