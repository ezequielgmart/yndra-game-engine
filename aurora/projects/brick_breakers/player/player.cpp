#include "player/player.h"
#include "render/IRenderer.h"
#include "game_objs/game_obj.h"
#include "world.h"
#include "input/IInput.h"
#include <iostream>

// --------------- IMPORTANT ---------------------------

// Note: We use GameObject::setCollider(...) (fully qualified) to make it clear that it is the base class setter and not something local, since collider_ is "hidden" by the derived class's member. It also works by simply writing setCollider(collider_.get()); here, collider_ resolves to the derived class's unique_ptr and .get() gives the Box2DCollider*/CircleCollider*, which implicitly converts to Collider2D*. I use the qualified form for clarity.

// --------------------------------------------------------
namespace aurora { 

    // Forwards the sprite path and renderer to the base class.
    // TO-DO: Entender que esta pasando aqui, porq ue se le agrega eso al constructor? 
    Player::Player(const std::string& player_sprite, IRenderer* renderer, IInput* input)
        : GameObject(player_sprite, renderer, input){}
        
    Player::~Player() {
        if (on_test_event_ != static_cast<std::size_t>(-1))
            World::instance().unsubscribe("ball_lost", on_test_event_);
    }

     // Initializes the player: loads its texture and sets its starting state.
    void Player::onInit() {
        
      on_test_event_ = (World::instance().subscribe("ball_lost", [this]() {
          
            loseALife(); // listening event "ball lost" if that happend  on the ball side, the player will be notified and the fn loseAlife() will be exececuted
      }));
        // aurora::World::instance().setGreeting("HOla desde world events"); 

        if (!renderer_) return;

        entityTex_ = renderer_->loadTexture(entity_sprite.c_str());

        // Source size of the sprite (the real PNG dimensions).
        real_width  = 1920.0f;
        real_height = 1280.0f;

        // Draw size on screen.
        expected_width  = 165.0f;
        expected_height = 35.0f;

        // Starting position on screen.
        x = 450.0f;
        y = 550.0f;

        lifes = 3; 

        // half extents from center
        float hw = expected_width  * 0.5f;
        float hh = expected_height * 0.19f;

        // The owner's (x, y) is the top-left corner of the sprite.
        // Collider defined symmetric around the sprite's CENTER:
        // left = -hw, top = -hh, right = +hw, bottom = +hh, and origin
        // placed at the center = (x + hw, y + hh).

        // The unique_ptr remains owned by the derived class (memory owner). The base class only stores a non-owning raw pointer so it can query it.
 
        collider_ = std::make_unique<Box2DCollider>(
            *this,
            x + hw, y + hh,       // origin = center of the sprite
            -hw, -hh, hw, hh,     // symmetric extents
            renderer_
        );

        
        // Register the collider with the base so getCollider() works.
        GameObject::setCollider(collider_.get());
    }

    
    // Per-frame action: draws the paddle at its current position.
    void Player::onUpdate() {
        selfDraw();
        playerMovement();

        // Keep the collider in sync with the owner's current position, then debug-draw it.
        if (collider_) {
            float cx = getX() + expected_width  * 0.5f;
            float cy = getY() + expected_height * 0.5f;
            collider_->setPosition(cx, cy);   // origin = center
            collider_->render();
        }
    }
    
    // ---- Player-specific methods ----


    void Player::playerMovement() {

        setSpeed(8.00f); 


        if (input_->isKeyDown(Key::Left)) {
            float nextX = getX() - getSpeed();
            if (nextX >= 0.0f) {
                setPosition(nextX, getY());
            }
        }

        if (input_->isKeyDown(Key::Right)) {
            float nextX = getX() + getSpeed();
            if (nextX < 652.0f) {
                setPosition(nextX, getY());
            }
        }
    }

    void Player::loseALife(){ 

        if (lifes <= 1) World::instance().publish("player_died");

        int lifesUpdated = getLifes() - 1;
        
        setLifes(lifesUpdated); 
        
        std::cout << "Ball out of bounds. Lifes remaining: " << lifesUpdated <<'\n';

    }
    
    void Player::restart(){ 
        float x = 450.0f;
        float y = 550.0f;
        int lifes = 3;
        
        setPosition(x, y); 
        setLifes(lifes);
    }
    // setters
    void Player::setSpeed(float value) { speed = value; }
    void Player::setLifes(int value) { lifes = value; }

    // getters
    float Player::getSpeed() const { return speed; }
    int Player::getLifes() const { return lifes; }
    
// ** aurora namespace end ** 
}