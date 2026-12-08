// ball_motor.cpp  (sólo la parte que menciona el paddle)
#include "lifes_system.h"
#include "world/world.h"
#include "world/event_bus.h"
#include "src/events/game_events.h"
#include "scene/scene.h"

#include "components/registry/component_registry.h"

#include "game_objects/game_object.h"     // GameObject::getComponent
#include "src/components/ball_motor.h"    // concrete BallMotor (public method)

/************************************
 * 
        Resolve the ball's BallMotor on demand and cache it.

        Why not in onInit(): LifesSystem is created before "ball-1" exists (see
        buildTestScene in main.cpp), so findByName would return nullptr there.
        Calling this inside the BallLostEvent handler guarantees the ball exists.
  
  
 */

BallMotor* LifesSystem::resolveBallMotor() {
    // Already resolved and still valid -> reuse it.
    if (ball_motor_) return ball_motor_;

    aurora::Scene* scene = aurora::World::instance().getLoadedScene();

    if (!scene) return nullptr;

    ball_ = scene->findByName("ball-1");
    if (ball_) {
        ball_motor_ = ball_->getComponent<BallMotor>();
    }
    return ball_motor_;
}

void LifesSystem::onInit() {
    auto& bus = aurora::EventBus::instance();


    // NOTE: we intentionally DO NOT resolve the ball here. At this point the
    // ball GameObject has not been created yet. It is resolved lazily in the
    // handler below via resolveBallMotor().

    // Subscribe and KEEP the returned token. Without keeping it, the handler
    // could never be removed and would dangle if `this` is destroyed.
    // We cast away `e`'s unused-ness by reading nothing: the event payload is
    // ignored because the system already owns its own life count.
    // If you prefer the payload as source of truth, use `e.remainingLives`.
    ball_lost_token_ = bus.subscribe<brick_breakers::BallLostEvent>(
        [this](const brick_breakers::BallLostEvent& /*e*/) {
            // Runs synchronously inside publish().
            // Do NOT destroy GameObjects here; set a flag instead.

            

            int remainingLifes = getLifesRemaining();

            if (remainingLifes > 0) {

                remainingLifes -= 1;
                setLifesRemaining(remainingLifes);

                
                // direct call to the ball motor (the Unity pattern).
                // resolveBallMotor() finds it on first loss; the ball exists by now.
                if (BallMotor* motor = resolveBallMotor()) {
                    motor->resetToAttached();
                }

            }
            
            // TODO: At 0 lives: no reset. Add game-over handling here later.
            printf("ball out of bounds: %d\n ", remainingLifes);
        });

    subscribed_to_ball_lost_ = true;
}


// RAII cleanup: remove the handler so `this` can be destroyed safely.
// unsubscribe<T>() also erases the token from the bus's tokenTypes_ map.
LifesSystem::~LifesSystem() {
    if (subscribed_to_ball_lost_) {
        aurora::EventBus::instance().unsubscribe<brick_breakers::BallLostEvent>(ball_lost_token_);
        subscribed_to_ball_lost_ = false;
    }
}

// Mark the parameters as intentionally unused so -Wextra stays silent.
void LifesSystem::onUpdate(float /*dt*/) { }

void LifesSystem::onCollisionEnter(aurora::Component& /*other*/) { }

void LifesSystem::setLifesRemaining(int value) { lifes_remaining_ = value; }
int LifesSystem::getLifesRemaining() const { return lifes_remaining_; }

AURORA_REGISTER_COMPONENT("LifesSystem", LifesSystem)