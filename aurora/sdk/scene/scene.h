/*
key points: 
 
1 GameObject* createGameObject(...) returns a non-owning raw pointer (the Scene retains ownership). Same pattern as addComponent returning T*.
2 Optional x/y with defaults (default parameters). This allows you to create an object without a position and place it later via Transform.
3 Private nextId_; a unique ID is always generated per createGameObject call. It is never reused (even if you destroy the object). That is contractual: monotonic IDs.
4 No setter for nextId_. The ID is controlled by Scene, not the outside world.
5 Non-copyable (same reasoning as GameObject). Movable is fine if you want it, or = delete as well. Do you want to = delete move too? To keep it simple, yes, delete both. The Scene doesn't move.
6 - Full #include "game_object.h" — yes, we include it here because GameObject cannot be forward-declared (we use it as a concrete type, not as an incomplete pointer, in createGameObject). Just remember that game_object.h only forward-declares Component, so there is no circular dependency with Scene.

*/

#pragma once
#include <vector>
#include <memory>
#include <string>
#include <functional>   // std::function for forEachObject
#include "game_objects/game_object.h"
#include "systems/physics/basic_physics.h"   // BasicPhysicsSystem (owned by value)

namespace aurora { 

    
class IInput;   //  forward declaration; we only store/forward a pointer.

    class Scene { 
        public:     

            explicit Scene(std::string name = "default")
            : name_(std::move(name)) {}

            ~Scene(); 

            /* the Scene needs the input to inject into every GameObject it creates. Passing by pointer (can be nullptr) keeps it optional and matches the non-owning style used for renderer/input across the engine. */

            void setInput(IInput* input) { input_ = input; }

            // Creates a GameObject with a unique id and an attached Transform.
            // Returns a raw (non-owning) pointer; the Scene owns the object.
            GameObject* createGameObject(const std::string& name, float x = 0.0f, float y = 0.0f);


            // Finds a GameObject by id. Returns nullptr if not found.
            GameObject* findById(int id) const;

            GameObject* findByName(std::string id) const;

            // Returns the number of live objects (useful for tests/debug).
            std::size_t getObjectCount() const;
            
            
            const std::string& getName() const { return name_; }
            
            // Advances the whole scene by one frame. The Scene owns its objects, so it
            // fans the same dt out to every GameObject (one linear pass).
            void update(float dt);

            /*
                function: fixedUpdate

                Context: Advances the whole scene by one fixed step. The Scene owns its objects, so it fans the SAME fixedDt out to every GameObject (one linear pass), exactly like update(). The difference is the CALLED HOOK: this one drives onFixedUpdate() (physics), while update() drives onUpdate() (per-frame). Called 0..N times per frame by Runtime's accumulator, ALWAYS with the same fixedDt, so physics is deterministic and framerate independent.

            */

            void fixedUpdate(float fixedDt); 

            // Removes every GameObject whose isDestroyRequested() is true.
            // MUST be called at a SAFE point: after update()/fixedUpdate(), never
            // inside a component callback. Structural changes go through Scene, so it
            // owns this sweep; no manager or gameplay type is involved.
            void flushDestroyRequests();

            // Invokes `fn` once per live GameObject, in creation order.
            // Systems (render, collision, ...) use this to traverse the Scene
            // without gaining access to the owning vector. The pointer is
            // non-owning and valid only during the call.
            void forEachObject(const std::function<void(GameObject*)>& fn) const;
            
            // No copy: the Scene uniquely owns its objects.
            Scene(const Scene&) = delete;
            Scene& operator=(const Scene&) = delete;

            // Removes every GameObject immediately. MUST be called at a SAFE point
            // (outside update()/fixedUpdate()/collision dispatch), e.g. before
            // rebuilding a level. Equivalent to Unity's SceneManager destroying the scene.
            void clearAllObjects();
            
            
            void clearAllObjectsExceptDontDestroyOnLoad();

        private: 
        
            std::string name_;

            std::vector<std::unique_ptr<GameObject>> gameObjects_;
            int nextId_{0};   // monotonically increasing id generator

            
            IInput* input_ = nullptr;   //  non-owning; injected into each GameObject.

            BasicPhysicsSystem physicsSystem_;   // runs once per fixed step

    };
}