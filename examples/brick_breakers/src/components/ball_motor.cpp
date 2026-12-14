
#include "world/world.h"
#include "world/event_bus.h"
#include "scene/scene.h"
#include <cstdio>
#include "game_objects/game_object.h"

// components
#include "components/transform/transform.h"
#include "components/registry/component_registry.h"
#include "components/body2d/body2d.h"              // Body2D (concrete type -> getComponent works)

// engine systems
#include "systems/input/key.h"  
#include "systems/input/IInput.h"   


// custom components 
#include "src/components/paddle_collider.h"       
#include "ball_motor.h"

// internal libs
#include <cmath>   // std::sin, std::cos



// -----------------------------------------------------------------------------
// Tunable parameters for the paddle-bounce 
// Kept as file-local constants so tuning does not require touching the header.
// -----------------------------------------------------------------------------
namespace {
    // Constant speed after a paddle bounce. "Constant" means the ball does NOT
    // lose or gain energy on the paddle: it always leaves at this magnitude,
    // and the ANGLE is what the player controls by hit position.
    constexpr float kPaddleBounceSpeed = 420.0f;       // units/second

    // 60 degrees in radians. This is the standard Brick-Breaker clamp: at the
    // very edge of the paddle the ball exits at 60 deg from vertical. It is
    // never horizontal (90 deg) so the ball cannot get stuck sliding along the
    // paddle line forever.
    constexpr float kMaxAngleRad = 1.04719755f;        // 60 * pi / 180
}


    void BallMotor::onInit() {
        aurora::Scene* scene = aurora::World::instance().findSceneByName("level_1");

        if (!scene) return;

        paddle_ = scene->findByName("paddle-1");  
            
        // Cache the ball's own Body2D (concrete type -> getComponent returns it).
        // Guard every use: a ball without Body2D simply will not be physics-driven.
        body_ = gameObject()->getComponent<aurora::Body2D>();

        // Start attached: Body2D must NOT move the ball yet. BallMotor owns the X while we follow the paddle. This is the "single writer" rule in action.
        if (body_) {
            body_->setIsKinematic(true);
            body_->setVelocity(0.0f, 0.0f);
        }


    }


    void BallMotor::onUpdate(float dt) {
        
        aurora::IInput* in = input();
        if (!in) return;

        aurora::Transform* ball_t = transform();
        if (!ball_t) return;

        // --- ATTACHED: follow the paddle horizontally -----------------------
        // We only write to Transform here because Body2D is kinematic and will
        // not integrate this frame. Never touch velocity in this state.

        if(is_attached_){

            if (paddle_) {
                if (auto* paddle_t = paddle_->getComponent<aurora::Transform>()) {
                    if (ball_t) {
                        ball_t->setPosition(paddle_t->getX(), ball_t->getY());
                    }
                }
            }

            

        }
        

        std::vector<int> display = aurora::World::instance().getDisplay();

        if(!getIsOutOfBouds()){

            if (ball_t->getY() > display[1]) {
                    setIsOutOfBouds(true);

                    auto& bus = aurora::EventBus::instance();

                    
                    // requires an integer "remainingLives". LifesSystem owns the actual
                    // count; this publishes 0 as a placeholder so the event validates.
                    // (If the design later wants BallMotor to omit the field, adjust the
                    // registry schema instead.)
                    aurora::EventBus::EventPayload payload;
                    payload["remainingLives"] = 0;
                    bus.publish("BallLostEvent", payload);
                }
        }
      
        shootBall(dt, in); 
        

        
        return;   // attached -> BallMotor is the only writer this frame

    }

    void BallMotor::onCollisionEnter(aurora::Component& other) {
        // Only act on PADDLE collisions. Everything else (walls, etc.) is handled
        // by the PhysicsSystem's specular reflection, exactly like before 4B.
        auto* paddleCollider = dynamic_cast<PaddleCollider*>(&other);
        if (paddleCollider == nullptr) {
            return;
        }

        // Defensive: we need the ball's Transform + Body2D and the paddle's Transform.
        aurora::Transform* ball_t   = transform();   // this is the BALL (component lives on it)
        aurora::Body2D*    body     = body_;         // cached in onInit
        aurora::Transform* paddle_t = other.getOwner()->getComponent<aurora::Transform>();

        if (!ball_t || !body || !paddle_t) return;

        // 1) Horizontal offset of the impact relative to the paddle center,
        //    normalized to [-1, +1]:
        //      -1 => ball hit the LEFT edge of the paddle
        //       0 => ball hit the center
        //      +1 => ball hit the RIGHT edge
        //    Divide by the paddle HALF-WIDTH, taken from the actual collider, so the
        //    tuning is invariant to the paddle's size.
        const float paddleHalfW = paddleCollider->getWidth() * 0.5f;

        if (paddleHalfW <= 0.0001f) return;   // degenerate collider -> bail out

        float offset = (ball_t->getX() - paddle_t->getX()) / paddleHalfW; 
        
        // Clamp in case the ball penetrated slightly past the paddle edge.
        if (offset < -1.0f) offset = -1.0f;
        if (offset >  1.0f) offset =  1.0f;

        // 2) Exit angle in radians. angle = 0 -> straight up.
        //    offset -1 -> -60 deg (up-left); offset +1 -> +60 deg (up-right).
        const float angle = offset * kMaxAngleRad;
        
        // 3) Decompose constant speed into that angle. Y-down convention =>
        //    the vertical component must point UP (negative Y).
        const float vx = std::sin(angle) * kPaddleBounceSpeed;
        const float vy = -std::cos(angle) * kPaddleBounceSpeed;

        // 4) Apply the new velocity. This is the KEY behavior of 4B: because the
        //    PhysicsSystem detects that we changed the velocity in this callback,
        //    it will SKIP its own specular reflection for the ball on this contact
        //    (see basic_physics.cpp). Without that skip, the ball would be reflected
        //    AGAIN, doubling the angle change and producing nonsense trajectories.
        body->setVelocity(vx, vy);

    }

    void BallMotor::shootBall(float dt, aurora::IInput* input){ 

        // --- SHOOT: leave ATTACHED state exactly once -----------------------
        // isKeyDown is "held this frame", so we gate on the state flag: after
        // the first press we flip is_attached_ to false and never re-shoot.
        if (input->isKeyDown(aurora::Key::Up)) {
            is_attached_ = false;

            if (body_) {
                // 1) Give it the launch velocity ONCE (units/second).
                body_->setVelocity(launchVelX_, launchVelY_);
                // 2) Hand control to physics: from now on Body2D integrates and
                //    PhysicsSystem reflects. Order matters only for readability;
                //    both happen before the next fixed step runs.
                body_->setIsKinematic(false);
            }
        }
    }

    void BallMotor::resetToAttached() {
        // 1) Re-enter ATTACHED: onUpdate() will follow the paddle again and
        //    shootBall() will accept the next Up press.
        is_attached_ = true;

        // 2) Clear the out-of-bounds latch so the ball can fall out (and trigger
        //    another BallLostEvent) next time.
        is_out_of_bouds = false;

        // 3) Snap the ball back onto the paddle (X and Y) so it is visible and
        //    ready to shoot, instead of sitting below the playfield.
        if (paddle_) {
            if (auto* paddle_t = paddle_->getComponent<aurora::Transform>()) {
                if (auto* ball_t = transform()) {
                    ball_t->setPosition(paddle_t->getX(), paddle_t->getY() - 16.0f);
                }
            }
        }

        // 4) Hand movement back to BallMotor: stop physics integration, zero the
        //    velocity so the ball does not drift while attached. Single-writer
        //    rule preserved: while attached, BallMotor owns X, Body2D owns nothing.
        if (body_) {
            body_->setVelocity(0.0f, 0.0f);
            body_->setIsKinematic(true);
        }
    }

    void BallMotor::setIsOutOfBouds(bool value){ is_out_of_bouds = value; }
    bool BallMotor::getIsOutOfBouds() const { return is_out_of_bouds; }

AURORA_REGISTER_COMPONENT("BallMotor", BallMotor)