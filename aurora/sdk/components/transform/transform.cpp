// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "transform.h"
#include "components/transform/rect_transform.h" 
#include "components/registry/component_registry.h"
#include "game_objects/game_object.h"     
#include "math/affine2d.h"
#include <cmath>

namespace aurora {


    Transform::Transform(GameObject* owner)
        : Component(owner) {}

    // -------------------------------------------------------------------------
    // WORLD API (FROZEN): delegates to / from LOCAL space via the parent.
    // -------------------------------------------------------------------------

    void Transform::setPosition(float x, float y) {
        // Public setter is WORLD (as before). setWorldPosition() converts to
        // local when a parent exists, keeping getX()/getY() == what was set.
        setWorldPosition(x, y);
    }

    void Transform::setX(float x) {
        // Only change X; keep the current world Y.
        setWorldPosition(x, getY());
    }

    void Transform::setY(float y) {
        // Only change Y; keep the current world X.
        setWorldPosition(getX(), y);
    }

    void Transform::setRotation(float value) { rotation = value; invalidateTree(); }
    void Transform::setScale(float value)    { scale = value;    invalidateTree(); }

    float Transform::getX() const { ensureWorld(); return worldX_; }
    float Transform::getY() const { ensureWorld(); return worldY_; }

    std::pair<float,float> Transform::getPosition() const {
        ensureWorld();
        return { worldX_, worldY_ };
    }

    // -------------------------------------------------------------------------
    // LOCAL API (NEW)
    // -------------------------------------------------------------------------

    void Transform::setLocalPosition(float localX, float localY) {
        localX_ = localX;
        localY_ = localY;
        invalidateTree();           // local changed -> self + descendants stale
    }

    std::pair<float,float> Transform::getLocalPosition() const {
        return { localX_, localY_ };
    }

 void Transform::setWorldPosition(float worldX, float worldY) {
        GameObject* owner = getOwner();
        GameObject* parent = owner ? owner->getParent() : nullptr;
        if (!parent) {
            localX_ = worldX;
            localY_ = worldY;
            invalidateTree();
            return;
        }

        Transform* pt = parent->getComponent<Transform>();
        if (!pt) {
            localX_ = worldX;
            localY_ = worldY;
            invalidateTree();
            return;
        }

        Affine2D pw = Affine2D::fromTRS(pt->getX(), pt->getY(),
                                        pt->getRotation(), pt->getScale());
        const float det = pw.a * pw.d - pw.b * pw.c;
        if (std::fabs(det) < 1e-6f) {
            localX_ = worldX - pw.tx;
            localY_ = worldY - pw.ty;
        } else {
            const float invDet = 1.0f / det;
            const float rx = worldX - pw.tx;
            const float ry = worldY - pw.ty;
            localX_ = ( pw.d * rx - pw.b * ry) * invDet;
            localY_ = (-pw.c * rx + pw.a * ry) * invDet;
        }
        invalidateTree();
    }
    void Transform::invalidateTree() {
        // Mark self dirty. The actual world recompute is lazy (ensureWorld).
        dirty_ = true;

        GameObject* owner = getOwner();
        if (!owner) return;

        // Propagate to every child's Transform so their cached world positions
        // become stale too. Recursion is safe: the tree is acyclic by contract
        // (GameObject::setParent rejects cycles).
        for (GameObject* child : owner->getChildren()) {
            if (!child) continue;
            if (Transform* ct = child->getComponent<Transform>()) {
                ct->invalidateTree();
            }
        }
    }

    // -------------------------------------------------------------------------
    // WORLD CACHE
    // -------------------------------------------------------------------------

    void Transform::ensureWorld() const {
        if (!dirty_) return;

        GameObject* owner  = getOwner();
        GameObject* parent = owner ? owner->getParent() : nullptr;

        if (!parent) {
            // Root: world == local (identical to the old behavior).
            worldX_ = localX_;
            worldY_ = localY_;
            dirty_  = false;
            return;
        }

        Transform* pt = parent->getComponent<Transform>();
        if (!pt) {
            // Parent has no Transform: fall back to absolute.
            worldX_ = localX_;
            worldY_ = localY_;
            dirty_  = false;
            return;
        }

        if (auto* rt = dynamic_cast<const RectTransform*>(this)) {
            float wx, wy, w, h;
            if (rt->resolveWorldRect(wx, wy, w, h)) {
                worldX_ = wx;
                worldY_ = wy;
                dirty_ = false;
                return;
            }
            // No UIFlat ancestor -> fall through to normal TRS resolution.
        }

        // world = world(parent) * local. Parent's world matrix already accounts
        // for the grand-parent (recursively), so this is a single composition.
        Affine2D pw = Affine2D::fromTRS(pt->getX(), pt->getY(),
                                        pt->getRotation(), pt->getScale());
        float wx = 0.0f, wy = 0.0f;
        pw.apply(localX_, localY_, wx, wy);
        worldX_ = wx;
        worldY_ = wy;
        dirty_  = false;
    }

    AURORA_REGISTER_COMPONENT("Transform", Transform)
}