// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#include "circle_collider.h"
#include "box_collider.h"
#include "components/transform/transform.h"
#include "components/registry/component_registry.h"

namespace aurora {

CircleCollider::CircleCollider(GameObject* owner, float radius)
    : Collider(owner), radius_(radius) {}

float CircleCollider::getX() const {
    // Without a Transform we cannot report a position. Falling back to 0 keeps the
    // caller's math well-defined; overlap methods already guard against transform_.
    return transform_ != nullptr ? transform_->getX() : 0.0f;
}

float CircleCollider::getY() const {
    return transform_ != nullptr ? transform_->getY() : 0.0f;
}

bool CircleCollider::overlaps(const Collider& other) const {
    // Double dispatch: let the OTHER collider decide how its shape compares to a circle.
    return other.overlapsCircle(*this);
}

bool CircleCollider::overlapsCircle(const CircleCollider& other) const {
    if (transform_ == nullptr || other.transform_ == nullptr) return false;

    const float dx = getX() - other.getX();
    const float dy = getY() - other.getY();

    const float radiusSum = radius_ + other.radius_;
    const float distSq = dx * dx + dy * dy;

    // Compare squared distances to avoid a sqrt.
    return distSq <= radiusSum * radiusSum;
}

bool CircleCollider::overlapsBox(const BoxCollider& other) const {
    // Delegate: the actual box-vs-circle math lives in BoxCollider. Swapping the
    // operand order via the other's method keeps a single source of truth.
    return other.overlapsCircle(*this);
}

AURORA_REGISTER_COMPONENT("CircleCollider", CircleCollider)

} // namespace aurora