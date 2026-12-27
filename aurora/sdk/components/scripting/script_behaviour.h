// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once

#include <string>
#include <pybind11/pybind11.h>

#include "components/behaviour/custom_behaviour.h"

namespace aurora {

namespace py = pybind11;

/*
  ScriptBehaviour
  ---------------
  The C++ <-> Python bridge. It is a CustomBehaviour (so it already has
  gameObject(), transform(), input()), and it forwards the 9 FROZEN HOOKS to a
  Python object that inherits from the exposed CustomBehaviour base.

  Design  :
    - There is ONE C++ component registered as "python". The scene
      JSON carries the script name in `data`, e.g. { "type": "python",
      "data": "ball_motor" }. loadScript() imports that module.
    - Class name convention: snake_case module -> PascalCase class.
      "ball_motor" -> class BallMotor. Implemented in snakeToPascal().
    - Owner reference: we inject `self.game_object = <GameObject>`
      ONCE in loadScript(). No per-frame lookups, O(1) access, scales with N.
    - Callable cache: each hook is resolved ONCE in loadScript() and stored as a
      py::object member. If the script does not define a hook, the cache stays
      None and the forward is a single boolean check (nearly free per frame).
      This avoids a py::object::attr("on_update") string lookup every frame.

  Error policy: a Python exception never crashes the engine. Every forward is
  wrapped so errors are logged to stderr and the hook is skipped for that frame.

  NOTE: this header cannot be included in TUs that are NOT linked against
  Python, because it pulls in pybind11. It is meant to be included only by
  scene_manager.cpp and its own .cpp.

  Script resolution (modular scripts):
    - A script lives at <assetsRoot>/scripts[/<sub-folders>]/Name.py.
    - The level JSON uses the SHORT name as the component `type`
      ("PaddleController"). It is registered as such in the ComponentRegistry.
    - loadScript() receives TWO strings:
         moduleName : folder-qualified module for Python's import
                      ("player/PaddleController")
         typeName   : the SHORT name used for getTypeName()/diagnostics
                      ("PaddleController")
    - The Python class name is always the leaf of the module path
      ("PaddleController"), never the folder path.
*/
class ScriptBehaviour : public CustomBehaviour {
public:
    using CustomBehaviour::CustomBehaviour;

    // Imports `moduleName` (folder-qualified), resolves the class named
    // `typeName` (short name), instantiates it, injects `game_object`, caches
    // callables and calls Python on_init once. Safe with an invalid name: logs
    // and stays in a no-op state.
    void loadScript(const std::string& moduleName, const std::string& typeName);

    // True if the Python instance was created successfully.
    bool isLoaded() const { return py_instance_.ptr() != nullptr; }

    bool hasScript() const { return !script_name_.empty(); }
    const std::string& getScriptName() const { return script_name_; }
    std::string getTypeName() const override;

    // --- The 9 frozen hooks (forwarded to Python; no-op if not loaded) ---
    void onInit() override;
    void onEnable() override;
    void onDisable() override;
    void onDestroy() override;

    void onUpdate(float dt) override;
    void onFixedUpdate(float fixedDt) override;

    void onCollisionEnter(Component& other) override;
    void onTriggerEnter(Component& other) override;
    void onTriggerExit(Component& other) override;

private:
    // Reflection helpers: resolve the optional callable and cache it.
    // Uses a template so the exact method name ("on_update", etc.) is a
    // compile-time constant, then stores the (possibly None) result in `slot`.
    void cacheCallable(py::object& slot, const char* methodName, py::object& instance);

    // After loadScript, we also bind the *inherited* _on_collision_enter_ style
    // hooks now, because we pass GameObject* not Collider, so a wrapper is
    // needed for the 2 collision/trigger hooks. Simpler: cache them as methods
    // on the Python side and adapt the argument in the C++ forward below.

    // The Python instance (py::none() if not loaded).
    py::object py_instance_;

    // Cached callables. Each is either a bound method or py::none().
    py::object py_on_init_;
    py::object py_on_enable_;
    py::object py_on_disable_;
    py::object py_on_destroy_;
    py::object py_on_update_;
    py::object py_on_fixed_update_;
    py::object py_on_collision_enter_;
    py::object py_on_trigger_enter_;
    py::object py_on_trigger_exit_;

    // Attempts an attribute lookup on the instance. Returns py::none() when the
    // attribute is missing, so callers can just `if (slot.ptr() != nullptr) {...}`.
    static py::object fetchMethod(py::object& instance, const char* name);
      std::string script_name_;
};

} // namespace aurora