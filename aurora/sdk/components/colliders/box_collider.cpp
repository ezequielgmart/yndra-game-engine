// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#include "box_collider.h"
#include "circle_collider.h"
#include "components/transform/transform.h"
#include "components/registry/component_registry.h"
#include <algorithm> 

namespace aurora {

BoxCollider::BoxCollider(GameObject* owner, float width, float height)
    : Collider(owner), width_(width), height_(height) {}

bool BoxCollider::overlaps(const Collider& other) const {
    // Double dispatch: let the OTHER collider decide how its shape compares to a box.
    return other.overlapsBox(*this);
}

bool BoxCollider::overlapsBox(const BoxCollider& other) const {
    // Guard: without a Transform we cannot compute geometry.
    if (transform_ == nullptr || other.transform_ == nullptr) return false;

    const float cx = transform_->getX();
    const float cy = transform_->getY();
    const float ox = other.transform_->getX();
    const float oy = other.transform_->getY();

    const float halfW = width_ * 0.5f;
    const float halfH = height_ * 0.5f;
    const float oHalfW = other.width_ * 0.5f;
    const float oHalfH = other.height_ * 0.5f;

    // AABB vs AABB: they are separated if they do not overlap on either axis.
    // (Y-down convention: "top" is the smaller Y.)
    const bool separated =
        (cx - halfW > ox + oHalfW) ||   // this entirely to the right of other
        (cx + halfW < ox - oHalfW) ||   // this entirely to the left of other
        (cy - halfH > oy + oHalfH) ||   // this entirely below other (Y-down)
        (cy + halfH < oy - oHalfH);     // this entirely above other

    return !separated;
}

bool BoxCollider::overlapsCircle(const CircleCollider& other) const {
    if (transform_ == nullptr) return false;

    const float halfW = width_ * 0.5f;
    const float halfH = height_ * 0.5f;

    // Box bounds (AABB) in world space, centered on this box's Transform.
    const float left   = transform_->getX() - halfW;
    const float right  = transform_->getX() + halfW;
    const float top    = transform_->getY() - halfH;
    const float bottom = transform_->getY() + halfH;

    // Clamp the circle's center to the box: this yields the closest point on the
    // box to the circle's center.
    const float closestX = std::clamp(other.getX(), left, right);
    const float closestY = std::clamp(other.getY(), top, bottom);

    const float dx = other.getX() - closestX;
    const float dy = other.getY() - closestY;
    const float distSq = dx * dx + dy * dy;

    // Compare squared distances to avoid a square root (cheaper, no precision loss).
    return distSq <= other.getRadius() * other.getRadius();
}


AURORA_REGISTER_COMPONENT("BoxCollider", BoxCollider);

} // namespace aurora