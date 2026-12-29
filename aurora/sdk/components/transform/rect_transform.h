// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once

#include "transform.h"
#include "math/vec2.h"

namespace aurora {

// RectTransform: UI-space transform. Inherits Transform so every API
// (getX/getY/setPosition/...) keeps working in WORLD coordinates.
// Adds the UI layout data: anchors, pivot, size and anchoredPosition.
 
 
class RectTransform : public Transform {
public:

    explicit RectTransform(GameObject* owner) : Transform(owner) {}
    ~RectTransform() override = default;

    // Anchor rectangle, normalized [0..1] relative to parent UIFlat.
    Vec2 getAnchorMin() const { return anchorMin_; }
    Vec2 getAnchorMax() const { return anchorMax_; }
    void setAnchorMin(const Vec2& a) { anchorMin_ = a; invalidateTree(); }
    void setAnchorMax(const Vec2& a) { anchorMax_ = a; invalidateTree(); }

    // Pivot, normalized [0..1] inside this rect (where local (0,0) sits).
    Vec2 getPivot() const { return pivot_; }
    void setPivot(const Vec2& p) { pivot_ = p; invalidateTree(); }

    // Size of the rect in UI units.
    float getWidth() const { return width_; }
    float getHeight() const { return height_; }
    void setSize(float w, float h) { width_ = w; height_ = h; invalidateTree(); }

    // Offset relative to the anchor (Unity-style anchoredPosition).
    Vec2 getAnchoredPosition() const { return anchoredPosition_; }
    void setAnchoredPosition(const Vec2& p) { anchoredPosition_ = p; invalidateTree(); }

    
    // Resolve this rect's WORLD position from its UI data (anchor/pivot/size/
    // anchoredPosition) against the nearest UIFlat ancestor. Returns false if
    // no UIFlat ancestor exists (nothing to resolve against).
    // Writes the resolved position into worldX/worldY and the resolved
    // size into outW/outH.
    bool resolveWorldRect(float& outWorldX, float& outWorldY,
                          float& outW, float& outH) const;

private:
    Vec2 anchorMin_{0.0f, 0.0f};
    Vec2 anchorMax_{0.0f, 0.0f};
    Vec2 pivot_{0.5f, 0.5f};
    Vec2 anchoredPosition_{0.0f, 0.0f};
    float width_{0.0f};
    float height_{0.0f};
};

} // namespace aurora