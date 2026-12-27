// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once
#include <string>
#include <memory>
#include <unordered_map>   
#include <typeindex>      
#include <utility>
#include <type_traits> 
#include <type_traits>
#include <algorithm>
#include <vector>         

namespace aurora {

class Component;
class IInput; 
class Transform; 
class RectTransform; 
/*
  GameObject
  ----------
  An entity in the game-object + component architecture.
 
  It is a plain container: it owns a set of components and nothing else. It holds
  NO game logic. Behavior and appearance come entirely from the components attached
  to it. Every GameObject gets its identity (id + name) from the owner that creates  it (the Scene), never from itself.
 
 
 */
class GameObject {
public:
    GameObject(int id, std::string name);
    ~GameObject();

    // No copy: a GameObject uniquely owns its components.
    GameObject(const GameObject&) = delete;
    GameObject& operator=(const GameObject&) = delete;

    // Movable: allow transferring ownership of the whole entity.
    GameObject(GameObject&&) noexcept = default;
    GameObject& operator=(GameObject&&) noexcept = default;

    int getId() const;
    const std::string& getName() const;
     // ---- HIERARCHY (parent/child) --------------------------------
    // parent_ and children_ are NON-OWNING: Scene owns every GameObject. They
    // only express the tree relationship (who follows whom).
    // Setting a parent also notifies the owner's Transform so cached world
    // positions are recomputed.
    void setParent(GameObject* newParent);      // nullptr = make it a root
    GameObject* getParent() const { return parent_; }
    const std::vector<GameObject*>& getChildren() const { return children_; }

    // True if this object already has a transform-like component (a base
    // Transform OR a RectTransform, since RectTransform derives from it).
    // Used to enforce "exactly one transform per node".
    bool hasTransformLike() const;

    // True if this node or any of its ancestors holds a UIFlat component.
    // Used to validate that a RectTransform lives inside a UI hierarchy.
    bool hasUIFlatAncestor() const;

    void setBuildMode(bool enabled) { buildMode_ = enabled; }
    bool isBuildMode() const { return buildMode_; }

    void setInput(IInput* input) { input_ = input; }
    IInput* getInput() const { return input_; }
    void fixedUpdate(float fixedDt);
    void update(float dt);

    template <typename T, typename... Args>
    T* addComponent(Args&&... args) {
        // Reject duplicate BEFORE constructing T.
        if (getComponent<T>() != nullptr) {
            return nullptr;
        }

        // RectTransform must have a UIFlat ancestor. Skip validation during
        // build because the two-pass parent linking hasn't run yet (the node's
        // parent chain is still empty at that point). Runtime adds are validated.
        if constexpr (std::is_same_v<T, RectTransform>) {
            if (!buildMode_ && !hasUIFlatAncestor()) {
                return nullptr;
            }
        }
        T* comp = new T(this, std::forward<Args>(args)...);
        components_.push_back(comp);
        return comp;
    }

    Component* addComponent(const std::string& name);
     
    void swapMandatoryTransformForRectTransform();

    template <typename T>
    T* getComponent() {
        for (auto* comp : components_) {
            if (auto* typed = dynamic_cast<T*>(comp)) {
                return typed;
            }
        }
        return nullptr;
    }

    template <typename T>
    const T* getComponent() const {
        return const_cast<GameObject*>(this)->getComponent<T>();
    }

    template <typename T>
    std::vector<T*> getComponents() {
        std::vector<T*> result;
        result.reserve(components_.size());
        for (auto* comp : components_) {
            if (auto* typed = dynamic_cast<T*>(comp)) {
                result.push_back(typed);
            }
        }
        return result;
    }

    template <typename T>
    std::vector<const T*> getComponents() const {
        std::vector<const T*> result;
        result.reserve(components_.size());
        for (const auto* comp : components_) {
            if (auto* typed = dynamic_cast<const T*>(comp)) {
                result.push_back(typed);
            }
        }
        return result;
    }

    
    template <typename T>
    bool hasComponent() const {
        return getComponent<T>() != nullptr;
    }

    template <typename T>
    bool removeComponent() {
        for (auto it = components_.begin(); it != components_.end(); ++it) {
            if (dynamic_cast<T*>(*it) != nullptr) {
                components_.erase(it); // does NOT delete the component (see doc above).
                return true;
            }
        }
        return false;
    }

    // Any component may request its owner's removal. Deferred: the Scene
    // performs the actual deletion at a safe point (never mid-dispatch).
    void requestDestroy() {
      // only allowed to mark to be detroyed no-perpetual objs 
      if(!perpetual_){
        destroy_requested_ = true;
      } 
    }
    void dontDestroyOnLoad()  { perpetual_ = true;  }
    bool isDestroyRequested() const { return destroy_requested_; }
    bool isPerpetual() const { return perpetual_;}
    void notifyDestroy();
    
    
private:
    int id;
    std::string name;

    
    bool destroy_requested_ = false;
    bool perpetual_ = false;
    
    
    bool buildMode_ = false;

    //  non-owning pointer to the input system. The engine (Runtime/Scene)
    // owns the actual IInput; the GameObject merely borrows it.
    IInput* input_ = nullptr;

    // One component per type. The key identifies the concrete type; the value owns
    // the component through the Component base class.
    std::vector<Component*> components_;

    GameObject* parent_ = nullptr;
    std::vector<GameObject*> children_;
  };

} // namespace aurora