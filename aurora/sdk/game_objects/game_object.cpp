#include "game_object.h"
#include "components/component_base.h"
#include "components/registry/component_registry.h"   
#include <cstdio>                            
#include <typeindex>                         
#include <typeinfo>                         

namespace aurora { 

    GameObject::GameObject(int id, std::string name)
        : id(id), name(std::move(name)) {}

    GameObject::~GameObject() {
        for (Component* comp : components_) {
            delete comp; 
        }
        components_.clear();
    }

    int GameObject::getId() const {
        return id;
    }

    const std::string& GameObject::getName() const {
        return name;
    }

    void GameObject::fixedUpdate(float fixedDt) {
        for (Component* comp : components_) {
            if (!comp || !comp->isEnabled()) continue; // guard against nullptr too
            comp->onFixedUpdate(fixedDt);              // virtual dispatch -> physics
        }
    }

    void GameObject::update(float dt) {
        for (Component* comp : components_) {
            // Disabled components are skipped entirely (no onUpdate).
            if (!comp || !comp->isEnabled()) continue;
            comp->onUpdate(dt);
        }
    }


    Component* GameObject::addComponent(const std::string& name) {
        std::unique_ptr<Component> component =
            ComponentRegistry::instance().create(name, this);

        if (!component) {
            std::fprintf(stderr,
                         "[GameObject] Unknown component '%s' requested on '%s'.\n",
                         name.c_str(), this->name.c_str());
            return nullptr;
        }

        Component* raw = component.get();
        const bool isUnique = ComponentRegistry::instance().isUnique(name);

        if (isUnique) {
            /*
             for a UNIQUE type that already exists (typically
              Transform, which Scene::createGameObject always pre-adds), do NOT
              reject the incoming instance. Instead, return the EXISTING
              component so the caller (applyComponentData) can overwrite its
              values with the JSON data. The incoming instance is freed by the
              unique_ptr going out of scope.

              This restores the pre-step-1 behavior where a JSON-declared
              Transform merged into the mandatory one created by the scene,
              and makes `{ "type": "Transform", data: {x, y, ...} }` work again
              without changing the scene format or making Transform repeatable.
            */
            const std::type_index newType(typeid(*raw));
            for (Component* existing : components_) {
                if (existing && std::type_index(typeid(*existing)) == newType) {
                    // Do NOT reject; return the existing one so data is applied to it.
                    // NOTE: `component` (unique_ptr) frees the discarded instance here.
                    return existing;
                }
            }
        }
        // If !isUnique (repeatable): no duplicate check, append as new.
        // If isUnique and no duplicate found: append the new one.

        components_.push_back(raw);
        component.release(); // ownership now belongs to this GameObject

        // Lifecycle: fully constructed and owned now -> onInit() once, then onEnable().
        raw->onInit();
        raw->onEnable();

        return raw;
    }

    void GameObject::notifyDestroy() {
    
        for (Component* comp : components_) {
            if (comp) {
                comp->onDestroy();
            }
        }
    }


}