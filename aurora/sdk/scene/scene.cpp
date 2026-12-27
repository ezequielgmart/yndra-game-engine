// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "scene.h"
#include "components/transform/transform.h"
#include <algorithm>   // std::remove_if
#include "world/world.h"

namespace aurora {

    Scene::~Scene() = default;

    /*
        Creates a new GameObject owned by the Scene and returns a non-owning raw pointer.
    */ 
    GameObject* Scene::createGameObject(const std::string& name, float x, float y) {
        // Generate a unique, strictly monotonic ID (never reused, even after destruction).
        int id = nextId_++;
        
        // Allocate the GameObject on the heap and attach its mandatory Transform component.
        auto obj = std::make_unique<GameObject>(id, name);
        obj->addComponent<Transform>();  // Transform is mandatory by design

        //  inject the input BEFORE any component can run logic. Components are created later via addComponent, so by the time onUpdate() runs, getInput() already returns a valid pointer.
        
        obj->setInput(World::instance().getInput());

        // Cache the raw pointer before moving ownership into the scene's container.
        GameObject* raw = obj.get();

        // Set the initial world position via the Transform component.
        if (auto* t = obj->getComponent<Transform>()) {
            t->setPosition(x, y);
        }

        // Transfer ownership of the GameObject to the Scene.
        gameObjects_.push_back(std::move(obj));
        
        return raw;
    }


    void Scene::flushDestroyRequests() {
        // First: propagate the destroy request to every descendant of any
        // object that is being destroyed. We do this in a first pass so that
        // ordering (parent before/after child in the vector) never matters.
        for (const auto& obj : gameObjects_) {
            if (obj && obj->isDestroyRequested()) {
                requestDestroyTree(obj.get());
            }
        }

        // Second: erase everything marked. Notify BEFORE erasing so
        // onDestroy() runs while the object is still fully alive.
        for (auto it = gameObjects_.begin(); it != gameObjects_.end(); ) {
            if ((*it) && (*it)->isDestroyRequested()) {
                (*it)->notifyDestroy();
                it = gameObjects_.erase(it);
            } else {
                ++it;
            }
        }
    }

    void Scene::requestDestroyTree(GameObject* obj) {
        if (!obj) return;
        obj->requestDestroy();
        // Copy the children list before recursing: a child's setParent (if any
        // during teardown) may mutate the vector mid-iteration.
        const std::vector<GameObject*> kids = obj->getChildren();
        for (GameObject* child : kids) {
            requestDestroyTree(child);
        }
    }

    /*
    
        Performs a linear search to find a GameObject by its unique ID.
        Returns a non-owning pointer to the object, or nullptr if not found.
    
    */ 
    GameObject* Scene::findById(int id) const {
        for (const auto& obj : gameObjects_) {
            if (obj->getId() == id) return obj.get();
        }
        return nullptr;
    }

    GameObject* Scene::findByName(const std::string& name) const {
        for (const auto& obj : gameObjects_) {
            if (obj && obj->getName() == name) return obj.get();
        }
        return nullptr;
    }

    /*
        Returns the total number of active GameObjects currently owned by the Scene - helpfull for debug.
    */
    std::size_t Scene::getObjectCount() const {
        return gameObjects_.size();
    }


    void Scene::update(float dt) {
        
        /* 
        
            Iterate BY INDEX and re-read size() each step.
            
            Scripts can create GameObjects from onUpdate. A range-for captures begin/end ONCE; the
            push_back in Scene::createGameObject may reallocate gameObjects_, which leaves that captured end dangling -> undefined behaviour, which surfaced as std::bad_array_new_length a few frames later.

            Index iteration re-reads the CURRENT buffer each step and is safe
            because during update objects are only APPENDED (never erased).

        
        */
                
        for (std::size_t i = 0; i < gameObjects_.size(); ++i) {
            if (gameObjects_[i]) gameObjects_[i]->update(dt);
        }
    }


    void Scene::fixedUpdate(float fixedDt) {
        // Same reasoning as update(): scripts can add GameObjects from
        // physics/behaviour hooks, so do not hold a range-for iterator.
        for (std::size_t i = 0; i < gameObjects_.size(); ++i) {
            if (gameObjects_[i]) gameObjects_[i]->fixedUpdate(fixedDt);
        }
    }

    void Scene::clearAllObjects() {
        // Detach hierarchy links first so no dangling parent_/children_ pointers
        // survive the destruction.
        for (auto& obj : gameObjects_) {
            if (obj) {
                if (GameObject* p = obj->getParent()) p->setParent(nullptr);
            }
        }
        for (auto& obj : gameObjects_) {
            if (obj) obj->notifyDestroy();
        }
        gameObjects_.clear();
    }

    void Scene::forEachObject(const std::function<void(GameObject*)>& fn) const {
        /*
            Iterate read-only: `gameObjects_` is the owning container. We hand each system a non-owning GameObject* so they can read components but never add/remove entities mid-iteration (structural changes go through Scene).
        
        */ 
        for (const auto& obj : gameObjects_) {
            fn(obj.get());
        }
    }


    void Scene::clearAllObjectsExceptDontDestroyOnLoad() {
        // Same detach pass, limited to non-perpetual objects.
        for (auto& obj : gameObjects_) {
            if (obj && !obj->isPerpetual()) {
                if (GameObject* p = obj->getParent()) p->setParent(nullptr);
            }
        }
        for (auto it = gameObjects_.begin(); it != gameObjects_.end(); ) {
            if (*it && !(*it)->isPerpetual()) {
                (*it)->notifyDestroy();
                it = gameObjects_.erase(it);
            } else {
                ++it;
            }
        }
    }
 /*  namespace aurora */
}