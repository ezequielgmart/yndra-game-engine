#include "brick.h"
#include "render/IRenderer.h"
#include "game_objs/game_obj.h"
#include "input/IInput.h"
#include <iostream>

namespace aurora {

    // Forwards the sprite path and renderer to the base class.
    Brick::Brick(const std::string& brick_sprite, IRenderer* renderer, IInput* input)
        : GameObject(brick_sprite, renderer, input) {}

    Brick::~Brick() = default;    


    void Brick::onInit(){
        
        if (!renderer_) return;
        
        entityTex_ = renderer_->loadTexture(entity_sprite.c_str());

        // Set the sizes on the BASE members (not shadowed copies).
        real_width      = 1920.0f;
        real_height     = 1080.0f;
        expected_width  = 75.0f;
        expected_height = 30.0f;

        
        // half extents from center
        float hw = expected_width  * 0.45f;
        float hh = expected_height * 0.45f;

        collider_ = std::make_unique<Box2DCollider>(
            *this,
            x + hw, y + hh,       // origin = center of the sprite
            -hw, -hh, hw, hh,     // symmetric extents
            renderer_
        );
        
        // Register the collider with the base so getCollider() works.
        GameObject::setCollider(collider_.get());

    }

    // responsible for locating the brick when the level is initializing
    // void Brick::initialStatus(int x, int y)
    
    // {
    //     break;
    // }
    
    // Per-frame action: draws the paddle at its current position.
    void Brick::onUpdate() {
        visibleToggle(); 
    }

    // --------- specifics methods ----------------

    void Brick::visibleToggle(){  

        if(!getIsActive()) return ; 

        selfDraw();

        // Keep the collider in sync with the owner's current position, then debug-draw it.
        if (collider_) {
            float cx = getX() + expected_width  * 0.5f;
            float cy = getY() + expected_height * 0.5f;
            collider_->setPosition(cx, cy);   // origin = center
            collider_->render();
        }


    }

    void Brick::onCollision(GameObject& other, Collider2D& otherCollider) {
        // rebounding logic handled on Ball obj
        if (getHealth() <= 0) return; // already destroyed -> no more damage

        float damage = 100; 

        takeDamage(damage);  

    }

    void Brick::takeDamage(int damage){
        int healthUpdated = getHealth() - damage;
        setHealth(healthUpdated);

        if (getHealth() <= 0) {
            setIsActive(false);
            // Unregister the collider so Game::checkCollisions() ignores this brick
            // from now on (it already skips objects with a null collider).
            GameObject::setCollider(nullptr);
        }
    }   

    // setters
    void Brick::setIsActive(bool value) { is_active = value; }
    void Brick::setHealth(int value) { health = value; }
    
    // getters
    bool  Brick::getIsActive() const { return is_active; }
    float Brick::getWidth()  const { return expected_width; }
    float Brick::getHeight() const { return expected_height; }
    int Brick::getHealth() const { return health; }
    
    // END namespace
}