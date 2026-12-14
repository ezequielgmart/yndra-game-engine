#include "python_engine.h"

#include <pybind11/embed.h>
#include <cstdlib> 
#include <cstdio>
#include <string>

namespace py = pybind11;

namespace aurora {

PythonEngine& PythonEngine::instance() {
    static PythonEngine engine;
    return engine;
}

PythonEngine::~PythonEngine() {
    // Last-resort cleanup. Runtime normally calls shutdown() explicitly before
    // the loop exits; this covers abnormal paths (early return).
    if (initialized_) shutdown();
}

bool PythonEngine::init(const std::string& scriptsDir) {
    /***
    TODO (before distribution): Hardcoded for local validation purposes only.
    Refactor into a portable path/configuration in a future step before shipping.
    ***/
    if (std::getenv("PYTHONHOME") == nullptr) {
        _putenv_s("PYTHONHOME", "C:\\msys64\\mingw64");
    }


    if (initialized_) return true;   // idempotent: already running

    try {
        // The engine lives for the whole process (NOT a ScopedInterpreter:
        // that would shut Python down when it goes out of scope).
        py::initialize_interpreter();

        // Register the scripts directory on sys.path so ScriptBehaviour can
        // simply `import <name>`.
        // NOTE: we deliberately avoid std::filesystem here. On MinGW, calling
        // std::filesystem::absolute() pulls in std::__codecvt_utf8_utf16<wchar_t>
        // symbols that the linker does not resolve for this object (undefined
        // reference to std::__codecvt_utf8_utf16_base<wchar_t>::...). A plain
        // string append gives the same result without those symbols.
        std::string dir = scriptsDir;

        py::module_ sys    = py::module_::import("sys");
        py::object  sysPath = sys.attr("path");
        sysPath.attr("append")(dir);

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