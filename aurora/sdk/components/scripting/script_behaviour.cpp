// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "components/registry/component_registry.h" 
#include "components/scripting/script_behaviour.h"

#include "world/world.h" 

#include <cstdio>
#include <exception>

#include "components/colliders/collider.h"
#include "game_objects/game_object.h"

namespace aurora {


/*
  fetchMethod
  -----------
  Look up a callable on the Python instance. Returns an EMPTY py::object
  (ptr() == nullptr) when the attribute is missing or not callable, so the
  forwarding code can test `slot.ptr() != nullptr` cheaply.

  IMPORTANT: we must NOT return py::none() on a miss. py::none() is a valid
  Python object (the Py_None singleton), so its ptr() is non-null and calling
  it raises "TypeError: 'NoneType' object is not callable". An empty
  py::object() is the only correct "no callable cached" sentinel.
*/
py::object ScriptBehaviour::fetchMethod(py::object& instance, const char* name) {
    if (!instance.ptr()) return py::object();

    PyObject* attr = PyObject_GetAttrString(instance.ptr(), name);
    if (!attr) {
        // Clear the AttributeError set by GetAttrString so it does not leak.
        PyErr_Clear();
        return py::object();
    }
    // Attribute exists but is not callable -> treat as absent.
    if (!PyCallable_Check(attr)) {
        Py_DECREF(attr);
        return py::object();
    }
    // Steal the new reference and return the callable.
    return py::reinterpret_steal<py::object>(attr);
}
void ScriptBehaviour::cacheCallable(py::object& slot, const char* methodName, py::object& instance) {
    slot = fetchMethod(instance, methodName);
}

void ScriptBehaviour::loadScript(const std::string& moduleName,
                                 const std::string& typeName) {
    if (isLoaded()) {
        return;
    }

    script_name_ = typeName;

    try {
        // ---------------------------------------------------------------
        // Import the script by its exact FILE PATH through importlib.util.
        // Why not py::module_::import("objs/BallMotor")?
        //   Python's import machinery treats the argument as a dotted module
        //   name, so a '/' inside it is NOT interpreted as a sub-path and
        //   raises ModuleNotFoundError. Loading by file location bypasses
        //   dotted-name resolution entirely: no __init__.py, no package
        //   rules, works for any folder depth.
        //
        // moduleName is "objs/BallMotor" (relative to scripts/). We build the
        // absolute path from <assetsRoot>/scripts/ + moduleName + ".py".
        // ---------------------------------------------------------------
        std::string filePath = World::instance().getAssetsRoot();
        if (!filePath.empty() && filePath.back() != '/') filePath += '/';
        filePath += "scripts/";
        filePath += moduleName;
        filePath += ".py";

        py::dict globals = py::globals();  // not used; kept for clarity only
        (void)globals;

        py::object importlibUtil = py::module_::import("importlib.util");
        py::object spec = importlibUtil.attr("spec_from_file_location")(
            py::str(typeName),            // module name (short name is fine)
            py::str(filePath)
        );

        if (spec.is_none()) {
            std::fprintf(stderr,
                "[ScriptBehaviour] Could not create module spec for '%s' (%s).\n",
                typeName.c_str(), filePath.c_str());
            return;
        }

        py::object moduleFromSpec = importlibUtil.attr("module_from_spec")(spec);

        // Execute the module body (defines the class). This is the step that
        // actually runs the .py file.
        py::object loader = spec.attr("loader");
        loader.attr("exec_module")(moduleFromSpec);

        // 2) Resolve the class: class name == short type name.
        py::object cls = moduleFromSpec.attr(typeName.c_str());

        // 3) Instantiate.
        py_instance_ = cls();

        // 4) Inject owner GameObject ONCE.
        py_instance_.attr("game_object") = py::cast(getOwner());

        // 5) Cache hooks (unchanged).
        cacheCallable(py_on_init_,           "on_init",             py_instance_);
        cacheCallable(py_on_enable_,         "on_enable",           py_instance_);
        cacheCallable(py_on_disable_,        "on_disable",          py_instance_);
        cacheCallable(py_on_destroy_,        "on_destroy",          py_instance_);
        cacheCallable(py_on_update_,         "on_update",           py_instance_);
        cacheCallable(py_on_fixed_update_,   "on_fixed_update",     py_instance_);
        cacheCallable(py_on_collision_enter_,"on_collision_enter",  py_instance_);
        cacheCallable(py_on_trigger_enter_,  "on_trigger_enter",    py_instance_);
        cacheCallable(py_on_trigger_exit_,   "on_trigger_exit",     py_instance_);

        // 6) on_init once, immediately.
        if (py_on_init_.ptr() != nullptr) {
            py_on_init_();
        }

        // 7) on_enable once (lifecycle contract).
        if (py_on_enable_.ptr() != nullptr) {
            py_on_enable_();
        }

    } catch (py::error_already_set& e) {
        std::fprintf(stderr,
            "[ScriptBehaviour] Python error while loading '%s' (module '%s'): %s\n",
            typeName.c_str(), moduleName.c_str(), e.what());
        py_instance_ = py::object();
        py_on_init_ = py_on_enable_ = py_on_disable_ = py_on_destroy_ = py::object();
        py_on_update_ = py_on_fixed_update_ = py_on_collision_enter_ = py::object();
        py_on_trigger_enter_ = py_on_trigger_exit_ = py::object();
    } catch (const std::exception& e) {
        std::fprintf(stderr,
            "[ScriptBehaviour] C++ error while loading '%s' (module '%s'): %s\n",
            typeName.c_str(), moduleName.c_str(), e.what());
    }
}

std::string ScriptBehaviour::getTypeName() const {
    return script_name_.empty() ? std::string("ScriptBehaviour") : script_name_;
}
// ---------------------------------------------------------------------------
// Hook forwarding.
// Every forward calls `if (slot.ptr() != nullptr)` first: if the script did
// not define that hook, we skip immediately (single pointer check).
// ---------------------------------------------------------------------------

void ScriptBehaviour::onInit() {
    // on_init already ran in loadScript(); nothing to do here.
    // (Kept for symmetry, since the hook is part of the frozen contract.)
}

void ScriptBehaviour::onEnable() {
    if (py_on_enable_.ptr() == nullptr) return;
    try {
        py_on_enable_();
    } catch (py::error_already_set& e) {
        std::fprintf(stderr, "[ScriptBehaviour] on_enable: %s\n", e.what());
    }
}

void ScriptBehaviour::onDisable() {
    if (py_on_disable_.ptr() == nullptr) return;
    try {
        py_on_disable_();
    } catch (py::error_already_set& e) {
        std::fprintf(stderr, "[ScriptBehaviour] on_disable: %s\n", e.what());
    }
}

void ScriptBehaviour::onDestroy() {
    if (py_on_destroy_.ptr() == nullptr) return;
    try {
        py_on_destroy_();
    } catch (py::error_already_set& e) {
        std::fprintf(stderr, "[ScriptBehaviour] on_destroy: %s\n", e.what());
    }
}

void ScriptBehaviour::onUpdate(float dt) {
    if (py_on_update_.ptr() == nullptr) return;
    try {
        py_on_update_(dt);
    } catch (py::error_already_set& e) {
        std::fprintf(stderr, "[ScriptBehaviour] on_update: %s\n", e.what());
    }
}

void ScriptBehaviour::onFixedUpdate(float fixedDt) {
    if (py_on_fixed_update_.ptr() == nullptr) return;
    try {
        py_on_fixed_update_(fixedDt);
    } catch (py::error_already_set& e) {
        std::fprintf(stderr, "[ScriptBehaviour] on_fixed_update: %s\n", e.what());
    }
}

// The collision/trigger hooks receive a Component& on the C++ side (the
// collider). Per the confirmed design, Python receives the *owner* GameObject.
// We dynamic_cast to Collider and take its owner; if it's not a Collider,
// we simply skip (a solid/trigger callback on a non-collider shouldn't happen).
void ScriptBehaviour::onCollisionEnter(Component& other) {
    if (py_on_collision_enter_.ptr() == nullptr) return;
    auto* collider = dynamic_cast<Collider*>(&other);
    if (!collider) return;
    GameObject* otherOwner = collider->getOwner();
    if (!otherOwner) return;
    try {
        py_on_collision_enter_(py::cast(otherOwner));
    } catch (py::error_already_set& e) {
        std::fprintf(stderr, "[ScriptBehaviour] on_collision_enter: %s\n", e.what());
    }
}

void ScriptBehaviour::onTriggerEnter(Component& other) {
    if (py_on_trigger_enter_.ptr() == nullptr) return;
    auto* collider = dynamic_cast<Collider*>(&other);
    if (!collider) return;
    GameObject* otherOwner = collider->getOwner();
    if (!otherOwner) return;
    try {
        py_on_trigger_enter_(py::cast(otherOwner));
    } catch (py::error_already_set& e) {
        std::fprintf(stderr, "[ScriptBehaviour] on_trigger_enter: %s\n", e.what());
    }
}

void ScriptBehaviour::onTriggerExit(Component& other) {
    if (py_on_trigger_exit_.ptr() == nullptr) return;
    auto* collider = dynamic_cast<Collider*>(&other);
    if (!collider) return;
    GameObject* otherOwner = collider->getOwner();
    if (!otherOwner) return;
    try {
        py_on_trigger_exit_(py::cast(otherOwner));
    } catch (py::error_already_set& e) {
        std::fprintf(stderr, "[ScriptBehaviour] on_trigger_exit: %s\n", e.what());
    }
}

// Register the component under the name "python". This is the Variant A entry
// point: scene JSON does { "type": "python", "data": "ball_motor" }.
// The macro is available from component_registry.h (pulled by component_base.h
// indirectly) — if it isn't visible here, add:
//   #include "components/registry/component_registry.h"
AURORA_REGISTER_COMPONENT("python", ScriptBehaviour)

} // namespace aurora