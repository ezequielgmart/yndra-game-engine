// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#pragma once

#include "collider.h"

namespace aurora {

/*
 * CircleCollider
 * --------------
 * A circle collider centered on the owner's Transform position. Stores only the
 * radius; the center comes from the Transform (single source of truth).
 *
 * The box-vs-circle geometry is intentionally NOT reimplemented here: overlapsBox
 * delegates to BoxCollider::overlapsCircle(*this), so the formula lives in exactly
 * one place (BoxCollider). This keeps circle and box results consistent by
 * construction.
 */
class CircleCollider : public Collider {
public:
    CircleCollider(GameObject* owner, float radius = 0.0f);

    ~CircleCollider() override = default;

    bool overlaps(const Collider& other) const override;
    bool overlapsBox(const BoxCollider& other) const override;
    bool overlapsCircle(const CircleCollider& other) const override;

    // World-space center / radius accessors used by BoxCollider::overlapsCircle().
    float getX() const;
    float getY() const;
    float getRadius() const { return radius_; }
    void setRadius(float radius) { radius_ = radius; }

    
private:
    float radius_ { 0.0f };
};

} // namespace aurora