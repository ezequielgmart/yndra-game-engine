
#include "brick_health_system.h"

#include "world/world.h"
#include "world/event_bus.h"
#include "scene/scene.h"
#include <cstdio>
#include "src/events/game_events.h"
#include "components/registry/component_registry.h"

// ---------------------------------------------------------------------------
// Event payload for this system.
// NOTE: as with BallLostEvent, this type must be declared ONCE in a shared
// header if any other .cpp publishes it. Declaring it here only works while
// this is the sole translation unit that references it.
// ---------------------------------------------------------------------------


// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

void BrickHealthSystem::onInit() {
    auto& bus = aurora::EventBus::instance();

    // Subscribe by event NAME and KEEP the token so ~BrickHealthSystem() can
    // unsubscribe. The payload carries the brick's GameObject id (JSON integer),
    // so we compare against our owner's id instead of a raw pointer.
    brick_was_hit_token_ = bus.subscribe(
        "BrickHitEvent",
        [this](const aurora::EventBus::EventPayload& e) {
            // THE FILTER: the bus notifies every subscriber. Ignore events that
            // are not addressed to MY brick. Without this, one hit damages the
            // whole grid.
            // Guard the field type defensively: payload must be an integer id.
            if (!e.contains("brick") || !e.at("brick").is_number_integer()) return;
            const int brickId = e.at("brick").get<int>();
            if (brickId != getOwner()->getId()) return;

            if (hit_points_ > 0) --hit_points_;
            brick_was_hit_ = true;
            if (hit_points_ == 0) getOwner()->requestDestroy();
        });

    subscribed_brick_was_hit_ = true;
}

void BrickHealthSystem::onUpdate(float /*dt*/) {
    // A per-frame hook is intentionally a no-op for now. Consume the hit latch
    // here if you need to react after the collision/event pass completes.
}


void BrickHealthSystem::onCollisionEnter(aurora::Component& /*other*/) {
}

BrickHealthSystem::~BrickHealthSystem() {
    // Unsubscribe before `this` disappears, otherwise the bus keeps a handler
    // capturing a dangling pointer. unsubscribe is a no-op if the token is missing.
    if (subscribed_brick_was_hit_) {
        aurora::EventBus::instance().unsubscribe("BrickHitEvent", brick_was_hit_token_);
        subscribed_brick_was_hit_ = false;
    }
}

// ---------------------------------------------------------------------------
// Health getters / setters
// ---------------------------------------------------------------------------

void BrickHealthSystem::setHealthRemaining(int value) {
    hit_points_ =  value;
}

int BrickHealthSystem::getHealthRemaining() const {
    return hit_points_;
}

void BrickHealthSystem::setHitPoints(int value) {
    // Max health is clamped to at least 1 so a brick is always destructible.
    hit_points_ = (value < 1) ? 1 : value;
}

int BrickHealthSystem::getHitPoints() const {
    return hit_points_;
}

void BrickHealthSystem::setBrickWasHit(bool value) {
    brick_was_hit_ = value;
}

bool BrickHealthSystem::getBrickWasHit() const {
    return brick_was_hit_;
}

bool BrickHealthSystem::consumeDestroyRequest() {
    const bool v = pending_destroy_;
    pending_destroy_ = false;
    return v;
}

AURORA_REGISTER_COMPONENT("BrickHealthSystem", BrickHealthSystem)