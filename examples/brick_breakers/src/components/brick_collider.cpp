#include "brick_collider.h"

// Concrete collider type needed for the dynamic_cast filter.
#include "components/colliders/circle_collider.h"

// EventBus + shared event definition (publisher side).
#include "world/event_bus.h"
#include "src/events/game_events.h"

void BrickCollider::onCollisionEnter(aurora::Component& other) {
    if (dynamic_cast<aurora::CircleCollider*>(&other) == nullptr) return;

    // getOwner() IS the brick that was hit; carry it in the payload.
    aurora::EventBus::instance()
        .publish(brick_breakers::BrickHitEvent{ getOwner() });
}