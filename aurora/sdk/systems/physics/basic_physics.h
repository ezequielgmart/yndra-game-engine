// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once 

#include <vector> 
#include <set>
#include <utility>

#include "components/transform/transform.h"
#include "components/body2d/body2d.h"
#include "components/colliders/collider.h"

namespace aurora { 

    class Scene; 
    class GameObject; 
    class Component;

    struct Body {
        Transform* transform = nullptr;   // source of truth for position
        Collider*  collider  = nullptr;   // geometry + overlap test
        Body2D*    body      = nullptr;   // null => STATIC (no velocity)
    };

    /*
        PhysicsSystem
        -------------
        Runs the "detect + resolve" phase of a fixed step, AFTER every Body2D has
        already integrated its velocity into its Transform (Body2D::onFixedUpdate).

        Responsibilities (and nothing else):
            1. Collect every object that has BOTH a Collider and a Transform.
            2. Test every pair with Collider::overlaps().
            3. For each overlapping pair that is not separated:
                a. fire onCollisionEnter() on BOTH colliders (A first, then B);
                b. compute collision normal + penetration;
                c. reflect the velocity of the DYNAMIC body (one with a Body2D);
                    a collider with NO Body2D is treated as STATIC (walls, paddle);
                d. push the Transform out of penetration (positional correction).

        Design rules:
            - It KNOWS COMPONENTS, NOT ENTITIES. It never mentions Ball, Paddle, Brick.
            - It does NOT store a per-object cache across frames: it rebuilds a small
            temporary list each step from the Scene (single forEachObject pass).
            - It never moves an object through anything other than its Transform, which
            remains the single source of truth for position.

        Determinism: callers must invoke step() exactly once per fixed step, after
        integration, so physics is identical regardless of framerate.
    */

    class BasicPhysicsSystem {
        public:
            BasicPhysicsSystem() = default;
            ~BasicPhysicsSystem() = default;

            /* 
                GLOBAL PHYSICS: the system receives every active scene, gath
                their collidables into ONE shared pool, and tests all pai
                This is what enables collisions BETWEEN additive scenes (Un
                without layers). Integration (Body2D) already ran per-scene
                Scene::fixedUpdate; this only detects + resolves contacts.
            */
            void step(const std::vector<Scene*>& scenes);

            /*
                Active trigger pairs from the previous fixed step, keyed by the two
                GameObject ids as (min,max) so ordering does not matter. Used to
                distinguish onTriggerEnter (pair not seen last step) from
                onTriggerExit (pair seen last step, gone now).
            */
            std::set<std::pair<int,int>> active_trigger_pairs_;

        private:
        
            void resolvePair(Body& a, Body& b, std::set<std::pair<int,int>>& current);

            void handleTriggerPair(Collider& a, Collider& b, std::set<std::pair<int,int>>& current);

            void resolveTriggerExits(const std::vector<std::pair<int, Collider*>>& idToCollider, std::set<std::pair<int,int>>&& current);

            void notifyAllComponentsForCollision(GameObject* owner, Component& otherCollider); 

            void notifyAllComponentsForTrigger(GameObject* owner, Component& otherCollider);

            void notifyAllComponentsForTriggerExit(GameObject* owner, Component& otherCollider);


    };

}