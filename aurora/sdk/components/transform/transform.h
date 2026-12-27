// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#pragma once
#include "components/component_base.h"

namespace aurora {

class GameObject;   // forward decl  


/*
  Transform
  ---------
  Position/rotation/scale of a GameObject.

  HIERARCHY:
    - A GameObject may have a PARENT (another GameObject). The Transform does
      NOT own the parent; it only reads it. Ownership stays in Scene.
    - Each Transform stores its LOCAL position (relative to the parent).
      The WORLD position is derived:  world = world(parent) * local.
    - If there is no parent, LOCAL == WORLD (exactly the old behavior).

  CONTRACT (unchanged, FROZEN):
    - getX()/getY()/setPosition() are WORLD space. Every existing consumer
      (physics, colliders, render, Python bindings) keeps working with zero
      changes because they were already using absolute positions.
    - New methods expose LOCAL space explicitly: getLocalX/Y/setLocalPosition.

  Rotation/scale are kept as SIMPLE values (not full matrices) to stay close
  to the existing API; the Affine2D helper is used only for composition.
*/


class Transform : public Component {

    public:
        explicit Transform(GameObject* owner);

        // ---- FROZEN API (Python bridge relies on these exact signatures) ----
        // WORLD space. Kept intentionally identical to the previous version.
        void setPosition(float x, float y);
        void setX(float x);
        void setY(float y);
        void setRotation(float rotation);
        void setScale(float scale);

        float getX() const;                 // WORLD
        float getY() const;                 // WORLD
        float getRotation() const { return rotation; }
        float getScale() const { return scale; }

        // Paired getter for setPosition() (WORLD). Returns (x, y) by value.
        std::pair<float,float> getPosition() const;

        // ---- NEW: LOCAL space (relative to the parent Transform) ------------
        // If the owner has no parent, local == world, so these match the
        // getters above. Used by the hierarchy and by UI (RectTransform).
        void  setLocalPosition(float localX, float localY);
        float getLocalX() const { return localX_; }
        float getLocalY() const { return localY_; }
        std::pair<float,float> getLocalPosition() const;

        // Writes a WORLD position. If there is a parent, it is converted back
        // into local space so the object still lands where requested.
        void setWorldPosition(float worldX, float worldY);

        // Called by GameObject::setParent(): the owner changed parent, so this
        // transform AND its descendants must recompute world positions.
        void onParentChanged() { invalidateTree(); }

    protected:
        // Making this protected lets subclasses (RectTransform) reuse it.

        // Marks THIS transform and every descendant as dirty, so cached world
        // positions are recomputed on next read. Called whenever this
        // transform's own state changes (move/rotate/scale) or when the tree
        // changes, because children depend on this transform's world matrix.
        void invalidateTree();

    private:
        // Recompute (and cache) the WORLD position from the current parent.
        // Const because it only updates the mutable cache, not the logical
        // state. See transform.cpp for the composition.
        void ensureWorld() const;

        // LOCAL position relative to the parent (or absolute if no parent).
        float localX_{0.0f};
        float localY_{0.0f};

        float rotation{0.0f};
        float scale{1.0f};

        // Cached WORLD position, recomputed on demand (mutable -> getX() can
        // fill it while remaining const).
        mutable float worldX_{0.0f};
        mutable float worldY_{0.0f};
        mutable bool  dirty_{true};
};

/* namespace aurora */
}  