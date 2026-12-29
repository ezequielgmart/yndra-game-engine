// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#pragma once 
#include "components/component_base.h"
#include "game_objects/game_object.h"

namespace aurora { 

// Body2D
// ------
// A physics body (Unity "Rigidbody2D"-like). CRITICAL RULE:
//   - It does NOT store position. Transform stays the single source of truth
//     for position (Collider and RenderSystem already read Transform).
//   - Body2D only stores velocity + simple material flags, and on every FIXED
//     step it integrates velocity INTO the Transform.
// That is what "Body2D controls the Transform" means: it writes position via
// Transform each fixed tick; it never holds a second copy of x/y.

    class Body2D : public Component { 

        public: 

            // The owner is injected by GameObject::addComponent, never passed by hand.
            explicit Body2D(GameObject* owner);
            
            ~Body2D() override = default;

            void setVelocity(float veloX, float veloY);
            void setVelocityX(float veloX);
            void setVelocityY(float veloY);
           
            // --- Body kind flags ---
            // A kinematic body is moved by gameplay code (e.g. the paddle following
            // input); a dynamic body is moved by the physics step (e.g. the ball).
            // Both still integrate here; the flag is for the system to know whether it
            // should apply forces/drag or just follow externally-set velocity.
            void setIsKinematic(bool value) { is_kinematic = value; }
            bool isKinematic() const        { return is_kinematic; }

            float getVelocityX() const { return velocityX; }
            float getVelocityY() const { return velocityY; }


            
    // Called once per FIXED timestep by the fixed loop (not by onUpdate).
    // Integrity: pos += velocity * fixedDt, written straight into Transform.
    void onFixedUpdate(float fixedDt) override;

        private: 
            bool is_kinematic{ false };
            float velocityX{0.0f}; 
            float velocityY{0.0f};

    }; 
}