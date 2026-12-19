// ball_motor.cpp  (sólo la parte que menciona el paddle)
#include "lifes_system.h"
#include "world/world.h"
#include "world/event_bus.h"
#include "src/events/game_events.h"
#include "scene/scene.h"
#include "scene/scene_manager.h"
#include "components/registry/component_registry.h"

#include "game_objects/game_object.h"     // GameObject::getComponent
// #include "src/components/ball_motor.h"    // concrete BallMotor (public method)

/************************************
 * 
        Resolve the ball's BallMotor on demand and cache it.

        Why not in onInit(): LifesSystem is created before "ball-1" exists (see
        buildTestScene in main.cpp), so findByName would return nullptr there.
        Calling this inside the BallLostEvent handler guarantees the ball exists.
  
  
 */

// BallMotor* LifesSystem::resolveBallMotor() {
//     // Already resolved and still valid -> reuse it.
//     if (ball_motor_) return ball_motor_;

//     aurora::Scene* scene = aurora::World::instance().findSceneByName("level_1");

//     if (!scene) return nullptr;

//     ball_ = scene->findByName("ball-1");
//     if (ball_) {
//         ball_motor_ = ball_->getComponent<BallMotor>();
//     }
//     return ball_motor_;
// }

void LifesSystem::onInit() {
    // auto& bus = aurora::EventBus::instance();
 
    //     ball_lost_token_ = bus.subscribe( "BallLostEvent", [this](const aurora::EventBus::EventPayload& /*e*/) {
    //         int remainingLifes = getLifesRemaining();

    //         if (remainingLifes <= 0) {
    //             // Announce the game-over. LifesSystem knows NOTHING about levels;
    //             // the GameManager listens and decides what to load next.
    //             // Empty payload -> JSON object (matches schema `{}`).
    //             aurora::EventBus::instance().publish(
    //                 "PlayerDiedEvent",
    //                 aurora::EventBus::EventPayload::object());
    //             return;
    //         }

    //         remainingLifes -= 1;
    //         setLifesRemaining(remainingLifes);
    //         if (BallMotor* motor = resolveBallMotor()) {
    //             motor->resetToAttached();
    //         }
    //         printf("ball out of bounds: %d\n ", remainingLifes);
    //     });
    // subscribed_to_ball_lost_ = true;
}


LifesSystem::~LifesSystem() {
    if (subscribed_to_ball_lost_) {
        aurora::EventBus::instance().unsubscribe("BallLostEvent", ball_lost_token_);
        subscribed_to_ball_lost_ = false;
    }
}


// Mark the parameters as intentionally unused so -Wextra stays silent.
void LifesSystem::onUpdate(float /*dt*/) {
    if (getLifesRemaining() <= 0) {
        aurora::EventBus::instance().publish(
            "PlayerDiedEvent",
            aurora::EventBus::EventPayload::object());
        return;
    }
}

void LifesSystem::onCollisionEnter(aurora::Component& /*other*/) { }

void LifesSystem::setLifesRemaining(int value) { lifes_remaining_ = value; }
int LifesSystem::getLifesRemaining() const { return lifes_remaining_; }

AURORA_REGISTER_COMPONENT("LifesSystem", LifesSystem)