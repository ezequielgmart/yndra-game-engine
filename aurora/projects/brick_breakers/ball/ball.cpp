#include "ball.h"
#include "render/IRenderer.h"
#include "game_objs/game_obj.h"
#include "player/player.h" 
#include "brick/brick.h" 
#include "input/IInput.h"
#include <iostream>
#include <cmath> // for std::abs

namespace aurora
{

    // Forwards the sprite path and renderer to the base class.
    Ball::Ball(const std::string& ball_sprite, IRenderer* renderer, IInput* input)
        : GameObject(ball_sprite, renderer, input) {}

    Ball::~Ball() = default;    

     // Initializes the player: loads its texture and sets its starting state.
    void Ball::onInit() {
        if (!renderer_) return;

        // on initial state, the ball should remain attached to the paddle
        setIsAttached(true); 

        entityTex_ = renderer_->loadTexture(entity_sprite.c_str());

        // Source size of the sprite (the real PNG dimensions).
        real_width  = 16.0f;
        real_height = 16.0f;

        // Draw size on screen.
        expected_width  = 20.0f;
        expected_height = 20.0f;

        // Circle collider: origin at the sprite's CENTER, radius = half width.
        float half = expected_width * 0.5f;
        collider_ = std::make_unique<CircleCollider>(
            *this,
            x + half, y + half,   // origin = center of the sprite
            half,                 // radius
            renderer_
        );

        // Register the collider with the base so getCollider() works.
        GameObject::setCollider(collider_.get());
    }

    
    void Ball::onUpdate() {
        
        startMovement();   // update position first

        movementHandler(); 
        selfDraw();

        // Keep the circle collider in sync with the owner, then debug-draw it.
        if (collider_ && !is_attached) {
            float cx = getX() + expected_width  * 0.5f;
            float cy = getY() + expected_height * 0.5f;
            collider_->setPosition(cx, cy);   // origin = center
            collider_->render();
        }
    }


    void Ball::onCollision(GameObject& other, Collider2D& otherCollider) {

        ballHitPaddleHandler(other, otherCollider);
        ballHitBrickHandler(other, otherCollider);
      
    }
        

    // ---- Specific methods ----


    void Ball::restart(){ 

        setIsOutOfBounds(true);
        setIsAttached(true);
    }
    void Ball::movementHandler() {

        if (is_attached) return;   // no movement while attached

        
        ballRebounding(); 

    }

    /**
     --------------- Key points explained :

        dynamic_cast<Player*>(&other) → since GameObject has a virtual destructor, the cast is valid. If it is not a paddle, it returns nullptr and we exit early. This replaces the dynamic_cast that would otherwise go in Game.

        otherCollider.getY() / getX() → the origin of the box collider is the center (as you built it in Player::onInit), so it already gives you the paddle's center without needing to add half-extents.

        directionY is set (= -|dirY| or = +|dirY|), not inverted (directionY = -directionY). This makes it idempotent: even if it is called multiple times during the overlap, the result is stable. That is why we do not need an anti-spam flag.
    */
        

    void Ball::ballHitPaddleHandler(GameObject& other, Collider2D& otherCollider){
                // ------------------------------------------------------------------
        // Case 1: the paddle. Keep the original, axis-aligned behavior because
        // the paddle is a known horizontal surface (always below the ball).
        // ------------------------------------------------------------------
        if (auto* paddle = dynamic_cast<Player*>(&other)) {
            // Decide the vertical side of impact by comparing the ball's center
            // with the paddle collider's center (both positioned this frame).
            float ballCenterY   = getY() + expected_height * 0.5f;
            float paddleCenterY = otherCollider.getY(); // collider origin = center
            bool  paddleIsBelow = paddleCenterY > ballCenterY;

            // Idempotent bounce: always push the ball AWAY from the paddle.
            directionY = paddleIsBelow ? -std::abs(directionY)
                                       :  std::abs(directionY);

            // Optional: angle based on where it hit the paddle.
            float ballCenterX   = getX() + expected_width * 0.5f;
            float paddleCenterX = otherCollider.getX();
            float halfWidth     = paddle->getExpectedWidth() * 0.5f;
            float offset        = (ballCenterX - paddleCenterX) / halfWidth; // -1..+1
            directionX          = offset * 3.0f;
            return;
        }

    }

    void Ball::ballHitBrickHandler(GameObject& other, Collider2D& otherCollider){ 
  // ------------------------------------------------------------------
        // Case 2: a brick. A brick can be hit on ANY of its four sides, so we
        // cannot assume a fixed axis like with the paddle. Instead we use the
        // "minimum penetration" rule: compare how deep the ball overlaps the
        // brick box on each axis, and flip only the axis that overlaps least
        // (that axis is the side the ball actually entered through).
        // ------------------------------------------------------------------
        auto* brick = dynamic_cast<Brick*>(&other);
        if (!brick) return;              // not a brick -> ignore


        // Only a box collider can be a brick; this cast gives us the geometry.
        // (The brick registers a Box2DCollider in its onInit().)
        auto* box = dynamic_cast<Box2DCollider*>(&otherCollider);
        if (!box) return;

        // ---- Geometry of both shapes (all in world space, centers) ----
        // Ball: circle defined by its center + radius.
        float ballCenterX = getX() + expected_width  * 0.5f;
        float ballCenterY = getY() + expected_height * 0.5f;
        float ballRadius  = expected_width * 0.5f; // same value used in onInit()

        // Brick: AABB defined by its center + relative extents.
        // left/right/top/bottom are signed extents around the center,
        // e.g. (-hw, +hw). Convert them to a half-size and a center.
        float brickCenterX = box->getX();
        float brickCenterY = box->getY();
        float brickHalfW   = (box->getRight() - box->getLeft())   * 0.5f;
        float brickHalfH   = (box->getBottom() - box->getTop())   * 0.5f;

        // ---- Penetration depth on each axis ----
        // penetrationX: how far the circle reaches INTO the box horizontally.
        // It is positive only while the shapes actually overlap on that axis.
        // overlapDist = (sum of half-sizes + radius) - distance between centers.
        float dx = std::abs(ballCenterX - brickCenterX);
        float dy = std::abs(ballCenterY - brickCenterY);

        float penetrationX = (brickHalfW + ballRadius) - dx;
        float penetrationY = (brickHalfH + ballRadius) - dy;

        // The collision check already confirmed an overlap (this function runs
        // only on collision), so at least one penetration is positive. The
        // SMALLER one tells us the shallow axis of contact -> the real side of
        // impact:
        //  - small penetrationX  => hit came from left or right -> flip X
        //  - small penetrationY  => hit came from top or bottom -> flip Y
        //
        // Anti-stuck: after flipping the direction we also PUSH the ball out of
        // the brick by exactly the penetration depth on the chosen axis. Without
        // this, the ball would still overlap on the next frame, flip again, and
        // "vibrate" against the brick edge. Pushing it just outside makes the
        // next frame start with no overlap, so the bounce happens only once.
        if (penetrationX < penetrationY) {
            // Horizontal impact: the ball was moving mostly left/right.
            directionX = -directionX;   // 1) reflect the velocity

            // 2) push out along X, toward the side the ball came from.
            //    If the ball center is to the LEFT of the brick center it must
            //    move further left (negative), otherwise further right (positive).
            float pushX = (ballCenterX < brickCenterX) ? -penetrationX : penetrationX;
            setX(getX() + pushX);
        } else {
            // Vertical impact: the ball was moving mostly up/down.
            directionY = -directionY;   // 1) reflect the velocity

            // 2) push out along Y, toward the side the ball came from.
            //    If the ball center is ABOVE the brick center it must move
            //    further up (negative Y), otherwise further down (positive Y).
            float pushY = (ballCenterY < brickCenterY) ? -penetrationY : penetrationY;
            setY(getY() + pushY);
        }
    }

    void Ball::ballRebounding(){ 
        // 1. Apply current velocity to get the next position.
        float playableFieldWidth = 800;
        float playableFieldHeight = 600; 

        float nextX = getX() + directionX;

        float nextY = getY() + directionY;

        // 2. Bounce off vertical walls (left/right) → flip X.

        if (nextX < 0.0f) {

            nextX = 0.0f;

            directionX = -directionX;

        } else if (nextX + expected_width > playableFieldWidth) {   // right edge

            nextX = playableFieldWidth - expected_width;

            directionX = -directionX;



        }

        // 3. Bounce off horizontal walls (top/bottom) → flip Y.

        if (nextY < 0.0f) {                                       // top

            nextY = 0.0f;

            directionY = -directionY;

            
            // restart();
        }  if (nextY > playableFieldHeight) { 
            
            World::instance().publish("ball_lost"); // removed: paddle_->loseALife();  -- we changed this approach to a event-queue (observer pattern)
            /* now if that happend, the ball obj will publish the event, and the observers (like player will react accordingly) */
            restart();

        }

        setPosition(nextX, nextY);
    }



    void Ball::startMovement() {
        if (!paddle_) return;

        // While attached: follow the paddle (top-left, centered, resting on top).

        if (is_attached) {
            float paddleCenterX = paddle_->getX() + paddle_->getExpectedWidth() * 0.5f;
            float cx = paddleCenterX - expected_width * 0.5f;
            float cy = paddle_->getY() - (expected_height * 0.35f); // more decimal, more space between paddled ant the ball on initial positions
            setPosition(cx, cy);

            // Fire on Up: detach and set an UP-ward velocity (negative Y = up).
            if (input_->isKeyDown(Key::Up)) {
                setIsAttached(false);
                setSpeed(4.0f);
                setDirectionX(-getSpeed());          // straight up; or e.g. 5.0f for an angle
                setDirectionY(-getSpeed());   // negative = upward
            }
        }
    }
    // -- getters
    float Ball::getSpeed() const { return speed; }
    float Ball::getDirectionX() const { return directionX; }
    float Ball::getDirectionY() const { return directionY; }
    float Ball::getAcceleration() const { return acceleration; }
    bool Ball::getIsAttached() const { return is_attached; }
    bool Ball::getIsOutOfBounds() const { return is_out_of_bounds; }

    // -- setters
    void Ball::setSpeed(float value) { speed = value; }
    void Ball::setDirectionX(float value) { directionX = value; }
    void Ball::setDirectionY(float value) { directionY = value; }
    void Ball::setAcceleration(float value) { acceleration = value; }
    void Ball::setIsAttached(bool value) { is_attached = value; }
    void Ball::setIsOutOfBounds(bool value) { is_out_of_bounds = value; }

} // namespace name

