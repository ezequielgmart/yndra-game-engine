#include "components/registry/component_registry.h" 
#include "components/scripting/script_behaviour.h"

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

void ScriptBehaviour::loadScript(const std::string& name) {
    // Idempotency: if already loaded, do not re-import.
    if (isLoaded()) {
        return;
    }

    // Record the bound name BEFORE the import attempt so hasScript()/getTypeName()
    // are meaningful even if the import fails (the factory still knows what it
    // was supposed to load, which makes diagnostics clearer).
    script_name_ = name;

    try {
        // 1) Import the module by name (sys.path contains the scripts dir).
        //    Convention: file stem == module name == Python class name, all in
        //    PascalCase ("BallMotor.py" -> module BallMotor -> class BallMotor).
        py::module_ module = py::module_::import(name.c_str());

        // 2) Resolve the class: same name as the module, no transformation.
        py::object cls = module.attr(name.c_str());

        // 3) Instantiate it. Convention: scripts use a no-arg constructor and
        //    read their data from `self.game_object`.
        py_instance_ = cls();

        // 4) inject the owner GameObject ONCE.
        py_instance_.attr("game_object") = py::cast(getOwner());

        // 5) Cache callables. If the script doesn't define a hook, the slot is
        //    None and the forward is a single `if` (near-zero cost).
        cacheCallable(py_on_init_,          "on_init",           py_instance_);
        cacheCallable(py_on_enable_,        "on_enable",         py_instance_);
        cacheCallable(py_on_disable_,       "on_disable",        py_instance_);
        cacheCallable(py_on_destroy_,       "on_destroy",        py_instance_);
        cacheCallable(py_on_update_,        "on_update",         py_instance_);
        cacheCallable(py_on_fixed_update_,  "on_fixed_update",   py_instance_);
        cacheCallable(py_on_collision_enter_,"on_collision_enter", py_instance_);
        cacheCallable(py_on_trigger_enter_, "on_trigger_enter",  py_instance_);
        cacheCallable(py_on_trigger_exit_,  "on_trigger_exit",   py_instance_);

        // 6) The Python on_init is called ONCE, immediately after creation.
        if (py_on_init_.ptr() != nullptr) {
            py_on_init_();
        }

        // 7) Also run the Python on_enable once, so the script lifecycle matches
        //    the C++ contract for a freshly added component.
        if (py_on_enable_.ptr() != nullptr) {
            py_on_enable_();
        }

    } catch (py::error_already_set& e) {
        std::fprintf(stderr, "[ScriptBehaviour] Python error while loading '%s': %s\n",
                     name.c_str(), e.what());
        py_instance_ = py::object();
        py_on_init_ = py_on_enable_ = py_on_disable_ = py_on_destroy_ = py::object();
        py_on_update_ = py_on_fixed_update_ = py_on_collision_enter_ = py::object();
        py_on_trigger_enter_ = py_on_trigger_exit_ = py::object();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "[ScriptBehaviour] C++ error while loading '%s': %s\n",
                     name.c_str(), e.what());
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