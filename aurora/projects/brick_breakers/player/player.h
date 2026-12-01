#pragma once 
#include "game_objs/game_obj.h"
#include "world.h"
#include "input/IInput.h"
#include "collider/collider.h"  
#include <memory>          // <-- for std::unique_ptr

namespace aurora { 

    class Player : public GameObject {

        private:
            // Member only Player has; GameObject knows nothing about it.
            float speed = 0.0f;   // pixels per second (or per frame)

            int lifes;  
            
            // Player OWNS its collider. unique_ptr = automatic free on destruction.
            std::unique_ptr<Box2DCollider> collider_;

            std::size_t on_test_event_ = 0; 

        public:
            // Passes the sprite path and renderer up to the base class.
            Player(const std::string& player_sprite, IRenderer* renderer, IInput* input);

            // Destructor. The base one is virtual, so this overrides correctly.
            ~Player() override;

            // Player-specific overrides.
            void onInit() override;    // initial state of the player
            void onUpdate() override;  // per-frame actions of the player


            // ---- Player-specific API (not present in GameObject) ----

            void playerMovement(); 
            void loseALife(); 
            void restart();
            
            // setters.
            void setSpeed(float value);
            void setLifes(int value);

            // getters
            float getSpeed() const;
            int getLifes() const;
    };

// ** aurora namespace end ** 
}