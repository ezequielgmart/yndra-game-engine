// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#pragma once

#include "components/component_base.h"
#include "components/colliders/layer.h" 

namespace aurora {

class Transform;
class BoxCollider;
class CircleCollider;

/*
 * Collider
 * --------
 * Abstract base for all 2D colliders. A collider is a COMPONENT: it lives in the
 * owning GameObject's component map (via addComponent<BoxCollider>() / etc.).
 *
 * Design decisions:
 *  - Does NOT store its own position. It reads the owner's Transform, which is the
 *    single source of truth. The collider is assumed to be centered on the owner's
 *    Transform position (no offset for now).
 *  - Caches a raw `Transform*` (non-owning) resolved at construction time for fast
 *    position reads. The owner is guaranteed to have a Transform (Scene always adds
 *    one first), so the pointer is expected to be non-null.
 *  - No debug rendering here. Debug drawing belongs to a future debug system.
 *  - No isTrigger. Add it later only if a game needs overlap-without-resolution.
 *
 * Collision detection uses double dispatch: overlaps() is called on one collider
 * with another as argument, and it forwards to the matching overlapsBox /
 * overlapsCircle override based on the other's concrete type.
 */
class Collider : public Component {
public:
    explicit Collider(GameObject* owner);

    // Virtual destructor: required because colliders are destroyed through the
    // Component* base held by the GameObject's component map.
    ~Collider() override = default;

    // Double dispatch entry point.
    virtual bool overlaps(const Collider& other) const = 0;
    virtual bool overlapsBox(const BoxCollider& other) const = 0;
    virtual bool overlapsCircle(const CircleCollider& other) const = 0;

    void   setLayer(Layer layer) { layer_ = layer; }
    Layer  getLayer() const      { return layer_; }

    void   setIsTrigger(bool value) { is_trigger_ = value; }
    bool   isTrigger() const        { return is_trigger_; }



protected:
    // Cached, non-owning pointer to the owner's Transform (single source of truth
    // for position). Never null under the Scene contract, but callers should not
    // rely on that if a GameObject is built manually.
    Transform* transform_ { nullptr };    
    
    // Collision category of this collider. Default keeps everything colliding.
    Layer layer_ { Layer::Default };  

    bool  is_trigger_ { false }; 
};

} // namespace aurora