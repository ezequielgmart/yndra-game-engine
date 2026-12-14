#pragma once

#include "components/colliders/box_collider.h"

/*
  BrickCollider
  -------------
  Marker subtype of BoxCollider that turns a brick into an EVENT PUBLISHER.

  Same rationale as PaddleCollider:
    - Type-safe identification at collision time via dynamic_cast (no names).
    - The publish site lives next to the geometry that triggers it.

  The brick does NOT decide the game rule (how much health is lost). It only
  reports WHAT happened: "a ball touched this brick". BrickHealthSystem owns
  the rule. That keeps the collider independent from the rule/lives model.
*/
class BrickCollider : public aurora::BoxCollider {
public:
    using aurora::BoxCollider::BoxCollider;   // ctor(GameObject*, float, float)

    // Detects ball-vs-brick and publishes brick_breakers::BrickHitEvent.
    void onCollisionEnter(aurora::Component& other) override;
    
};