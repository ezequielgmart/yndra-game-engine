// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#include "body2d.h"
#include "components/transform/transform.h"   
#include "components/registry/component_registry.h"

namespace aurora { 

    Body2D::Body2D(GameObject* owner) 
        : Component(owner){}

    void Body2D::setVelocity(float vx, float vy) {
        velocityX = vx;
        velocityY = vy;
    }

        
    void Body2D::setVelocityX(float vx) { velocityX = vx; }
    void Body2D::setVelocityY(float vy) { velocityY = vy; }

   void Body2D::onFixedUpdate(float fixedDt) {
        // KINEMATIC GUARD (Paso 4A):
        //   A kinematic body is positioned by gameplay code (e.g. BallMotor
        //   gluing the ball to the paddle), NOT by the physics step. If we let
        //   this function integrate while kinematic, the Transform would be
        //   written by TWO places at once (Body2D + BallMotor) and the ball
        //   would drift/vibrate while attached. Returning early here keeps a
        //   SINGLE writer per state: kinematic -> gameplay code, dynamic -> us.
        if (isKinematic()) return;

        // Resolve the owner's Transform (single source of truth for position).
        // Scene::createGameObject always attaches a Transform, but we guard anyway.
        GameObject* owner = getOwner();
        if (owner == nullptr) return;

        Transform* t = owner->getComponent<Transform>();
        if (t == nullptr) return;

        // Integrate: newPos = oldPos + velocity(units/sec) * fixedDt(seconds).
        // Because fixedDt is ALWAYS the same value, physics runs identically on
        // every machine regardless of framerate (that is the whole point of the
        // fixed step). We write the result INTO the Transform, not into Body2D.
        const float nextX = t->getX() + velocityX * fixedDt;
        const float nextY = t->getY() + velocityY * fixedDt;

        t->setPosition(nextX, nextY);
    }
    
AURORA_REGISTER_COMPONENT("Body2D", Body2D);
}

