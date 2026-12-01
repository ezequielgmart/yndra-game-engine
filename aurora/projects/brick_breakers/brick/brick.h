#pragma once
#include "game_objs/game_obj.h"
#include "render/IRenderer.h"
#include "collider/collider.h"      
#include <memory>    

namespace aurora { 

    class Brick : public GameObject { 

        private: 

            bool is_active = true; 
            
            // Source size of the sprite (the real PNG dimensions).
            // Draw size on screen.
            int health = 100; 
            // float width = 150.00f; 
            // float height = 150.00f;

            std::unique_ptr<Box2DCollider> collider_;
            
            
        public:
        
            // Passes the srpite path and renderer up to the base class 
            
            Brick(const std::string& brick_sprite, IRenderer* renderer, IInput* input);

            // destructor 

            ~Brick() override; 

            void onInit() override;
            void onUpdate() override;
            
            void onCollision(GameObject& other, Collider2D& otherCollider) override; 

        
            // ---- this obj API (not present in GameObject) ----

            void takeDamage(int damage); 
            void visibleToggle(); 

            // setters
            void setIsActive(bool value);
            void setHealth(int health);

            // getters
            bool  getIsActive() const;
            float getWidth()  const;   // expected_width  (draw size)
            float getHeight() const;   // expected_height (draw size)
            int getHealth() const;   // expected_height (draw size)

    };

    /* END namespace */
}