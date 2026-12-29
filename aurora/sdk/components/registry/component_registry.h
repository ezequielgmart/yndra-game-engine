// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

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
  main.cpp or the Runtime again.

    each registration carries a `unique` flag.
    - unique == true  (default): the type may appear at most once per GameObject.
    - unique == false           : the type is repeatable (e.g. Python
      ScriptBehaviours), so a GameObject may hold several instances.
    The flag travels with the registration entry, so no code needs to
    special-case any name or language.
*/
class ComponentRegistry {
public:

    using Factory = std::function<std::unique_ptr<Component>(GameObject* owner)>;

    static ComponentRegistry& instance();

    void registerFactory(const std::string& name,
                         const std::type_info& type,
                         Factory factory,
                         bool unique = true);   

    std::vector<std::string> getRegisteredNames() const;

    std::unique_ptr<Component> create(const std::string& name, GameObject* owner) const;

    bool has(const std::string& name) const;

    bool isUnique(const std::string& name) const;

    // No copy/move: it is a process-wide singleton.
    ComponentRegistry(const ComponentRegistry&) = delete;
    ComponentRegistry& operator=(const ComponentRegistry&) = delete;

    const std::string* getTypeName(const std::type_info& type) const;

private:
    ComponentRegistry() = default;

    struct Entry {
        Factory factory;
        bool unique = true;
    };

    std::unordered_map<std::string, Entry> factories_;
    std::unordered_map<std::type_index, std::string> namesByType_;
};

} // namespace aurora

/*
  AURORA_REGISTER_COMPONENT("Name", Type)
  ----------------------------------------
  Self-registers `Type` in the global registry under the string "Name".
  Uniqueness defaults to true. The macro is unchanged; it simply
  relies on the registerFactory default parameter.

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