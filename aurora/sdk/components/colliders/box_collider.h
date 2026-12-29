// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#pragma once

#include "collider.h"

namespace aurora {

/*
 * BoxCollider
 * -----------
 * An axis-aligned box (AABB) collider centered on the owner's Transform position.
 * It stores only size (width/height); the center comes from the Transform.
 *
 * Coordinate convention (SDL-like): Y grows downward, so "top" has a smaller Y
 * than "bottom". This is documented so callers are not confused by the naming.
 *
 * The box-vs-circle geometry lives here (overlapsCircle). CircleCollider delegates
 * its overlapsBox() to this class to avoid duplicating the formula.
 */
class BoxCollider : public Collider {
public:
    // Creates a box collider centered on the owner's Transform.
    // width/height are the full extents (not half-extents).
    BoxCollider(GameObject* owner, float width = 0.0f, float height = 0.0f);

    ~BoxCollider() override = default;

    bool overlaps(const Collider& other) const override;
    bool overlapsBox(const BoxCollider& other) const override;
    bool overlapsCircle(const CircleCollider& other) const override;

    float getWidth()  const { return width_; }
    float getHeight() const { return height_; }
    void setWidth(float width)   { width_  = width;  }
    void setHeight(float height) { height_ = height; }
    
    void setSize(float width, float height) { width_ = width; height_ = height; }

private:
    float width_  { 0.0f };
    float height_ { 0.0f };
};

} // namespace aurora