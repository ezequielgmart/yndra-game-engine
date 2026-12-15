#pragma once

#include <string>

namespace aurora {

/*
  PythonEngine
  ------------
  Owns the lifecycle of the embedded Python interpreter (pybind11::embed).

  Why a dedicated object instead of calling Py_Initialize() from Runtime:
    - ONE place decides WHEN Python starts and stops. Today Runtime calls
      initPython() before the first loadScene(); if that order ever changes,
      only this file is affected.
    - It is idempotent: initPython() twice is a no-op (guarded by `initialized_`).
      This matters because Runtime::run() is the only caller today, but a test
      or a tool might also call it.
    - It owns sys.path setup so ScriptBehaviour can do a plain
      `import ball_motor` without knowing about directories.

  IMPORTANT: initPython() MUST run BEFORE any SceneManager::loadScene() call,
  because creating entities (and therefore ScriptBehaviours) imports scripts.
*/
class PythonEngine {
public:
    // Returns the process-wide engine instance.
    static PythonEngine& instance();

    // Starts the interpreter and appends <scriptsDir> to sys.path.
    // Returns false if the interpreter could not be started (the runtime must
    // then continue WITHOUT scripting rather than crash).
    bool init(const std::string& scriptsDir);

    // Stops the interpreter. Safe to call even if init() never ran or was called
    // twice; ~PythonEngine() calls it as a last-resort safety net.
    void shutdown();

    // True between a successful init() and shutdown().
    bool isInitialized() const { return initialized_; }

    PythonEngine(const PythonEngine&) = delete;
    PythonEngine& operator=(const PythonEngine&) = delete;

private:
    PythonEngine() = default;
    ~PythonEngine();

    bool initialized_{false};
};

} // namespace aurora