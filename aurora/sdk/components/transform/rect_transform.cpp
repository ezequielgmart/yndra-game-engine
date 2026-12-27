// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "rect_transform.h"
#include "components/registry/component_registry.h"
#include "components/flat/ui_flat.h"  
#include "game_objects/game_object.h"   

namespace aurora {

// Register the component so the JSON loader and GameObject::addComponent("RectTransform")
// can resolve it by name. RectTransform inherits Transform, so it is NOT unique by itself;
// uniqueness per node is enforced in GameObject::addComponent  
AURORA_REGISTER_COMPONENT("RectTransform", RectTransform)

bool RectTransform::resolveWorldRect(float& outWorldX, float& outWorldY,
                                     float& outW, float& outH) const {
    // Size is whatever the rect declares; UI space == world units for now.
    outW = width_;
    outH = height_;

    // Walk up to the nearest UIFlat ancestor (canvas). If none, cannot resolve.
    const GameObject* owner = getOwner();
    if (!owner) return false;

    const UIFlat* flat = nullptr;
    const GameObject* canvasNode = nullptr;
    for (const GameObject* cur = owner; cur != nullptr; cur = cur->getParent()) {
        if (const UIFlat* f = cur->getComponent<UIFlat>()) {
            flat = f;
            canvasNode = cur;
            break;
        }
    }
    if (!flat) return false;

    // Canvas rect in world space: center is the canvas node's Transform world
    // pos, size comes from UIFlat. We assume the canvas is centered on its
    // Transform.
    const Transform* ct = canvasNode->getComponent<Transform>();
    const float canvasCx = ct ? ct->getX() : 0.0f;
    const float canvasCy = ct ? ct->getY() : 0.0f;
    const float canvasW  = flat->getWidth();
    const float canvasH  = flat->getHeight();

    // Y-DOWN convention (same as the game world: y=0 top, y grows downward).
    // Canvas left/top edges in world coordinates.
    const float canvasLeft = canvasCx - canvasW * 0.5f;
    const float canvasTop  = canvasCy - canvasH * 0.5f;

    // Anchor point in world. anchorMin.y = 0 -> TOP edge of the canvas,
    // anchorMin.y = 1 -> BOTTOM edge (Y-DOWN: y increases downward).
    const float anchorWorldX = canvasLeft + anchorMin_.x * canvasW;
    const float anchorWorldY = canvasTop  + anchorMin_.y * canvasH;

    // The pivot point of THIS rect sits at (anchor + anchoredPosition). In
    // Y-DOWN, a positive anchoredPosition.y pushes the pivot DOWN (down ==
    // larger y). The rect's center is offset from the pivot by (0.5 - pivot.y)
    // along the axis — same formula both ways since the rect is symmetric.
    outWorldX = anchorWorldX + anchoredPosition_.x + (0.5f - pivot_.x) * width_;
    outWorldY = anchorWorldY + anchoredPosition_.y + (0.5f - pivot_.y) * height_;
    return true;
}

} // namespace aurora