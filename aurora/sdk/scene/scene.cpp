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
    // Two-phase removal: we cannot erase from gameObjects_ while iterating it.
    // Use std::remove_if on the owning vector: it keeps the relative order of
    // the surviving unique_ptrs and destroys the rest when the tail is erased.
    //
    // NOTE: unique_ptr's destructor is what actually runs ~GameObject, which is
    // where each Component's destructor (and the RAII unsubscribe) executes.
    gameObjects_.erase(
        std::remove_if(gameObjects_.begin(), gameObjects_.end(),
            [](const std::unique_ptr<GameObject>& obj) {
                // Defensive: a null slot should also be pruned.
                if (!obj) return true;
                return obj->isDestroyRequested();
            }),
        gameObjects_.end()
    );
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

    GameObject* Scene::findByName(std::string name) const {
        for (const auto& obj : gameObjects_) {
            if (obj->getName() == name) return obj.get();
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

    /* 
        // Mirror of update(), but for the fixed-timestep phase.
    // GameObject::fixedUpdate fans fixedDt out to every component's onFixedUpdate.
    
    */

    void Scene::fixedUpdate(float fixedDt) {
        // Phase 1: every Body2D integrates velocity -> Transform.
        for (const auto& obj : gameObjects_) {
            obj->fixedUpdate(fixedDt);
        }
        // Phase 2: detect + resolve contacts AFTER all positions are integrated,
        // so collision uses this step's final positions (no tunneling between steps).
        physicsSystem_.step(*this);
    }

    void Scene::clearAllObjects() {
        // unique_ptr destructors run here -> each GameObject deletes its components.
        // DO NOT reset nextId_: IDs are contractual and monotonic, documenting that
        // even after a restart an id is never reused (prevents stale-handle bugs).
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
        // Two-phase removal, identical pattern to flushDestroyRequests:
        // std::remove_if keeps the surviving unique_ptrs in order and the tail erase
        // destroys the rest (running ~GameObject -> ~Component of the removed ones).
        gameObjects_.erase(
            std::remove_if(gameObjects_.begin(), gameObjects_.end(),
                [](const std::unique_ptr<GameObject>& obj) {
                    if (!obj) return true;                       // prune null slots
                    return !obj->isPerpetual();          // keep persistent
                }),
            gameObjects_.end()
        );
        // NOTE: nextId_ is intentionally NOT reset (monotonic ids are contractual).
    }
 /*  namespace aurora */
}