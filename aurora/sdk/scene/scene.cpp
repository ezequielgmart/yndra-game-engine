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
        // Remove every GameObject whose destroy was requested. Notify BEFORE
        // erasing so onDestroy() runs while the object is still fully alive.
        for (auto it = gameObjects_.begin(); it != gameObjects_.end(); ) {
            if ((*it) && (*it)->isDestroyRequested()) {
                (*it)->notifyDestroy();           
                it = gameObjects_.erase(it);     
            } else {
                ++it;
            }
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
        
        for (const auto& obj : gameObjects_) {
            obj->update(dt);
        }
    }


    void Scene::fixedUpdate(float fixedDt) {
        //  every Body2D integrates velocity -> Transform.
        for (const auto& obj : gameObjects_) {
            obj->fixedUpdate(fixedDt);
        }

    }

    void Scene::clearAllObjects() {
        // Immediate full wipe. Notify each object first, then release them all.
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
        // Wipe everything EXCEPT perpetual objects (DontDestroyOnLoad). Perpetual objects are NOT destroyed -> do NOT notify them.
        for (auto it = gameObjects_.begin(); it != gameObjects_.end(); ) {
            if (*it && !(*it)->isPerpetual()) {
                (*it)->notifyDestroy();           // NEW: fire onDestroy() once
                it = gameObjects_.erase(it);
            } else {
                ++it;
            }
        }
    }
 /*  namespace aurora */
}