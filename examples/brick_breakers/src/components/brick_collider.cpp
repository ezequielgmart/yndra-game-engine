#include "brick_collider.h"
#include "components/colliders/circle_collider.h"

// EventBus + GameObject (payload carries the brick id).
#include "world/event_bus.h"
#include "game_objects/game_object.h"

void BrickCollider::onCollisionEnter(aurora::Component& other) {
    aurora::EventBus::instance().publish(
        "BrickHitEvent",
        aurora::EventBus::EventPayload{ { "brick", getOwner()->getId() } });
}