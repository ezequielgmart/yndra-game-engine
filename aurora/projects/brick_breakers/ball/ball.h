#pragma once
#include "game_objs/game_obj.h"
#include "player/player.h"
#include "render/IRenderer.h"
#include "collider/circle_collider.h"
#include "collider/collider.h"      // <-- include: Player now knows Box2DCollider
#include <memory>    


namespace aurora { 

    class Ball : public GameObject {

        private:
            float speed = 0.0f;
            float directionX = 0.0f; 
            float directionY = 0.0f; 
            float acceleration = 0.0f; 
            bool is_attached = true;
            bool is_out_of_bounds = false; 

            // the ball needs to know the player's state to start running or follow his position if it's not running. 
            
            Player* paddle_ = nullptr;   // NOT owned
            
            //Ball owns its collider. unique_ptr = automatic free on destruction.
            std::unique_ptr<CircleCollider> collider_;

        public:
            // Passes the sprite path and renderer up to the base class.
            Ball(const std::string& ball_sprite, IRenderer* renderer, IInput* input);

            // Destructor. The base one is virtual, so this overrides correctly.
            ~Ball() override;

            void setPaddle(Player* paddle) { paddle_ = paddle; }   // weak, not owned

            // This obj sppecific overrides.

            void onInit() override;    // initial state of the player
            void onUpdate() override;  // per-frame actions of the player
            void onCollision(GameObject& other, Collider2D& otherCollider) override; // reacts when we hit something. 
            /**
             * For now only the paddle causes a bounce; other collisions are ignored.
             * Why? Ball is the only one that needs to react. Note: ball.h already includes game_obj.h and collider.h, so GameObject and Collider2D are available.
             */


            // ---- this obj API (not present in GameObject) ----

            void startMovement();  // -- start the positioning
            void movementHandler();  
            void ballRebounding(); 
            void ballHitPaddleHandler(GameObject& other, Collider2D& otherCollider); 
            void ballHitBrickHandler(GameObject& other, Collider2D& otherCollider); 
            void restart(); 

            
            // setters
            void setSpeed(float value);
            void setDirectionX(float value);
            void setDirectionY(float value);
            void setAcceleration(float value);
            void setIsAttached(bool value); 
            void setIsOutOfBounds(bool value); 

            // getters
            float getSpeed() const;
            float getDirectionX() const;
            float getDirectionY() const;
            float getAcceleration() const;
            bool  getIsAttached() const; 
            bool getIsOutOfBounds() const; 
    };

// ** aurora namespace end ** 
}
