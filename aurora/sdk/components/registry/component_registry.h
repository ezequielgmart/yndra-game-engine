#pragma once

#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <typeindex>  
#include <typeinfo> 
#include <vector> 

namespace aurora {

// Forward declaration only: the registry stores factories that produce
// Components, but it never dereferences them here.
class Component;
class GameObject;

/*
  ComponentRegistry
  -----------------
  Name -> factory map so components can be created BY STRING at runtime
  (e.g. from JSON level files) instead of by concrete type at compile time.

  This is the piece that lets game code self-register: the developer drops a
  .cpp in examples/<game>/code/, adds ONE macro line, and never touches
  main.cpp or the Runtime again. build.py already compiles every .cpp under
  that folder, so the registration runs before main().

  Why a function-local singleton (not a global variable):
    - Avoids the classic "static initialization order fiasco": every call to
      instance() returns a fully-constructed registry, no matter who calls it
      first.
 

  Factory signature matches GameObject::addComponent<T>(): the owner GameObject*
  is ALWAYS injected by the caller (the GameObject itself), never by game code.
*/
class ComponentRegistry {
public:
    // Builds a fresh component bound to `owner`. Returns nullptr if the name
    // is not registered.
    using Factory = std::function<std::unique_ptr<Component>(GameObject* owner)>;

    // Returns the one global registry.
    static ComponentRegistry& instance();

    // Registers `factory` under `name`. If `name` is already taken, the
    // existing factory is kept and a warning is printed once (safer than a
    // silent override that could hide duplicate names across files).
    void registerFactory(const std::string& name,
                         const std::type_info& type,
                         Factory factory);


    std::vector<std::string> getRegisteredNames() const;
    // Creates the component registered under `name`, or nullptr if absent.
    // Caller owns the returned unique_ptr (typically moved into a GameObject).
    std::unique_ptr<Component> create(const std::string& name, GameObject* owner) const;

    // True if a factory is registered for `name`.
    bool has(const std::string& name) const;

    // No copy/move: it is a process-wide singleton.
    ComponentRegistry(const ComponentRegistry&) = delete;
    ComponentRegistry& operator=(const ComponentRegistry&) = delete;

    const std::string* getTypeName(const std::type_info& type) const;

private:
    ComponentRegistry() = default;

    std::unordered_map<std::string, Factory> factories_;
        std::unordered_map<std::type_index, std::string> namesByType_;
};

} // namespace aurora

/*
  AURORA_REGISTER_COMPONENT("Name", Type)
  ----------------------------------------
  Self-registers `Type` in the global registry under the string "Name".

  How it works: it expands into a file-scope static object whose constructor
  registers the factory at program startup (before main()). Because build.py
  passes every .cpp directly to the compiler/linker, the translation unit is
  always linked, so the constructor always runs. (If the engine ever switches
  to static .a libraries per module, those modules must be linked with
  --whole-archive or an explicit "anchor" reference to keep this alive.)

  Usage, at the bottom of a component's .cpp:

      AURORA_REGISTER_COMPONENT("PaddleMotor", PaddleMotor)
*/
#define AURORA_REGISTER_COMPONENT(name, type)                                      \
    AURORA_DETAIL_REGISTER_COMPONENT_EXPAND(name, type, __COUNTER__)

#define AURORA_DETAIL_REGISTER_COMPONENT_EXPAND(name, type, counter)               \
    AURORA_DETAIL_REGISTER_COMPONENT_IMPL(name, type, counter)

#define AURORA_DETAIL_REGISTER_COMPONENT_IMPL(name, type, counter)                 \
    namespace {                                                                    \
        const bool aurora_reg_##counter = []() {                                   \
            ::aurora::ComponentRegistry::instance().registerFactory(               \
                (name),                                                            \
                typeid(type),                                                      \
                [](::aurora::GameObject* owner)                                    \
                    -> std::unique_ptr<::aurora::Component> {                      \
                    return std::make_unique<type>(owner);                          \
                });                                                                \
            return true;                                                           \
        }();                                                                       \
    }