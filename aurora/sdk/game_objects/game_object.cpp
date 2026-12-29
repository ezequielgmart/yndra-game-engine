// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#include "game_object.h"

#include "components/component_base.h"
#include "components/registry/component_registry.h"   
#include "components/transform/transform.h" 
#include "components/transform/rect_transform.h" 
#include "components/flat/ui_flat.h" 

#include <algorithm>  
#include <cstdio>                            
#include <typeindex>                         
#include <typeinfo>                         

namespace aurora { 

    GameObject::GameObject(int id, std::string name)
        : id(id), name(std::move(name)) {}

    GameObject::~GameObject() {
        // Detach from our parent so it does not keep a dangling child pointer,
        // and clear our own children list so nothing walks into freed memory.
        // The parent's children_ must be scrubbed BEFORE we are freed: any other
        // node still holding us in children_ would dereference freed memory.
        if (parent_) {
            auto& siblings = parent_->children_;
            siblings.erase(std::remove(siblings.begin(), siblings.end(), this),
                           siblings.end());
        }
        // We do not own children_, but drop our references to them (non-owning).
        children_.clear();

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


    void GameObject::setParent(GameObject* newParent) {
        if (newParent == parent_) return;          // no-op: already there

        // Avoid cycles: the new parent cannot be this object or one of its
        // descendants (walking up from newParent must not reach `this`).
        for (GameObject* p = newParent; p != nullptr; p = p->parent_) {
            if (p == this) {
                std::fprintf(stderr,
                    "[GameObject] setParent('%s' -> '%s') rejected: would create a cycle.\n",
                    name.c_str(), newParent ? newParent->getName().c_str() : "null");
                return;
            }
        }

        // Detach from the old parent's children list.
        if (parent_) {
            auto& oldKids = parent_->children_;
            oldKids.erase(std::remove(oldKids.begin(), oldKids.end(), this),
                          oldKids.end());
        }

        parent_ = newParent;

        // Attach to the new parent's children list.
        if (parent_) {
            parent_->children_.push_back(this);
        }

        // The Transform must recompute its world position under the new parent.
        if (Transform* t = getComponent<Transform>()) {
            t->onParentChanged();
        }
    }

    bool GameObject::hasTransformLike() const {
        // RectTransform derives from Transform, so a dynamic_cast to Transform
        // catches BOTH. That is the invariant "one transform per node".
        return getComponent<Transform>() != nullptr;
    }

    bool GameObject::hasUIFlatAncestor() const {
        // Walk up the parent chain (including this node) looking for a UIFlat.
        // The RectTransform rule: it must be parented, directly or transitively,
        // under a UIFlat. Starting from `this` lets a UIFlat node itself hold
        // a RectTransform if desired (same node == its own UI root).
        const GameObject* cur = this;

        while (cur != nullptr) {
            if (cur->getComponent<UIFlat>() != nullptr) {
                return true;
            }
            cur = cur->getParent();
        }

        return false;
    }

    void GameObject::swapMandatoryTransformForRectTransform() {
        // Delete only the plain mandatory Transform. If the node already has
        // a RectTransform (e.g. prefab already brought one), there is nothing
        // to do: the RectTransform is the "one transform" of the node.
        if (getComponent<RectTransform>() != nullptr) {
            return;
        }
        Transform* baseTr = getComponent<Transform>();
        if (!baseTr) {
            return;
        }

        // Remove from the vector (find by exact typeid so we don't accidentally
        // match a RectTransform through the inheritance chain).
        const std::type_index baseType(typeid(Transform));
        for (auto it = components_.begin(); it != components_.end(); ++it) {
            if (*it && std::type_index(typeid(**it)) == baseType) {
                delete *it;                      // free the mandatory Transform
                components_.erase(it);           // drop the dangling slot
                return;
            }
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

        // "One transform per node" rule for string-based creation.
        // - "Transform" when a RectTransform is already present: reject
        //   (the RectTransform is the node's transform — a plain one is below it).
        // - "RectTransform" when a plain Transform is present:
        //       * during build: SWAP the mandatory Transform for the RectTransform
        //         (the loader pre-attaches a Transform that the JSON is about
        //         to replace).
        //       * at runtime:  reject (a real "one transform per node" violation).
        if (name == "Transform" && getComponent<RectTransform>() != nullptr) {
            return nullptr;
        }
        if (name == "RectTransform" && getComponent<RectTransform>() == nullptr) {
            if (getComponent<Transform>() != nullptr) {
                if (buildMode_) {
                    swapMandatoryTransformForRectTransform();
                } else {
                    return nullptr;          // runtime violation of the rule
                }
            }
        }

        if (name == "RectTransform" && !buildMode_ && !hasUIFlatAncestor()) {
            return nullptr;
        }

        // ... existing unique/type_index/onInit/onEnable logic unchanged ...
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