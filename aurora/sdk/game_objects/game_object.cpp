#include "game_object.h"
#include "components/component_base.h"
#include "components/registry/component_registry.h"   // ComponentRegistry
#include <cstdio>                            // std::fprintf, std::stderr
#include <typeindex>                         // std::type_index
#include <typeinfo>                          // typeid

namespace aurora { 

    
    /* 

    name is taken by value then moved into the member: the caller decides whether to copy or move in, and we avoid an extra copy here.

    */ 
    GameObject::GameObject(int id, std::string name)
        : id(id), name(std::move(name)) {}

    /* 

    Defined here (not = default in the header) because this is where Component is
    fully known, letting unique_ptr<Component> invoke the correct derived destructor.

    */
    GameObject::~GameObject() = default;

    int GameObject::getId() const {
        return id;
    }

    const std::string& GameObject::getName() const {
        return name;
    }

    void GameObject::fixedUpdate(float fixedDt) {
        for (auto& entry : components) {
           
            if (!entry.second->isEnabled()) continue;
            entry.second->onFixedUpdate(fixedDt);  // virtual dispatch -> physics
        }
    }

    void GameObject::update(float dt) {
       
        for (auto& entry : components) {
            // Disabled components are skipped entirely (no onUpdate).
            if (!entry.second->isEnabled()) continue;
            entry.second->onUpdate(dt);
        }
    }

    Component* GameObject::addComponent(const std::string& name) {
        // Ask the registry for a fresh instance. The registry injects `this`
        // as the owner, mirroring the addComponent<T> template contract.
        std::unique_ptr<Component> component =
            ComponentRegistry::instance().create(name, this);

        if (!component) {
            std::fprintf(stderr,
                         "[GameObject] Unknown component '%s' requested on '%s'.\n",
                         name.c_str(), this->name.c_str());
            return nullptr;   // nothing to adopt
        }

        // Take a raw observer pointer before moving ownership into the map.
        Component* raw = component.get();

        // Key by the CONCRETE type, exactly like the template overload, so the
        // one-component-per-type rule holds regardless of how it was created.
        components[std::type_index(typeid(*raw))] = std::move(component);

        // Lifecycle: fully constructed and owned now -> onInit() once.
        raw->onInit();

        raw->onEnable();

        return raw;
    }

    void GameObject::notifyDestroy() {
        // Walk every component and run its destroy hook exactly once.
        for (auto& entry : components) {
            if (entry.second) {
                entry.second->onDestroy();
            }
        }
    }

}