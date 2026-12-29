// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "basic_physics.h"
#include <cstdio>    
#include "scene/scene.h"
#include "game_objects/game_object.h"
#include "components/transform/transform.h"
#include "components/body2d/body2d.h"
#include "components/colliders/collider.h"
#include "components/colliders/box_collider.h"
#include "components/colliders/circle_collider.h"
#include "world/world.h"
#include <vector>
#include <cmath>
#include <algorithm>

namespace aurora { 

    // Convenience alias: Body now lives in the header but is used everywhere in
    using Body = aurora::Body;

    namespace { 


        // Small struct describing how two shapes touch.
        struct Contact {
            float nx = 0.0f;        // normal pointing from A towards B
            float ny = 0.0f;
            float penetration = 0;  // overlap depth along the normal (>= 0)
        };

        /*
            ------------ Box vs Box (AABB) ------------------------

                A is this box, B is the other. Normal points from A to B.

            --------------------------------------------------------
        */
        bool boxVsBox(const Transform& ta, const BoxCollider& ba, const Transform& tb, const BoxCollider& bb, Contact& out) {

            const float ahw = ba.getWidth()  * 0.5f;
            const float ahh = ba.getHeight() * 0.5f;
            const float bhw = bb.getWidth()  * 0.5f;
            const float bhh = bb.getHeight() * 0.5f;

            const float dx = tb.getX() - ta.getX();
            const float dy = tb.getY() - ta.getY();

            // Overlap on each axis (sum of half-extents minus center distance).
            const float overlapX = (ahw + bhw) - std::fabs(dx);
            const float overlapY = (ahh + bhh) - std::fabs(dy);

            if (overlapX <= 0.0f || overlapY <= 0.0f) return false;  // separated

            // Minimum penetration axis = the real side of contact.
            if (overlapX < overlapY) {
                out.nx = (dx < 0.0f) ? -1.0f : 1.0f;   // push B away from A on X
                out.ny = 0.0f;
                out.penetration = overlapX;
            } else {
                out.nx = 0.0f;
                out.ny = (dy < 0.0f) ? -1.0f : 1.0f;   // push B away from A on Y
                out.penetration = overlapY;
            }
            return true;
        }

        /*
            ---- Circle vs Circle ----
         
          
        */
        bool circleVsCircle(const Transform& ta, const CircleCollider& ca, const Transform& tb, const CircleCollider& cb, Contact& out) {

            const float dx = tb.getX() - ta.getX();
            const float dy = tb.getY() - ta.getY();
            const float r  = ca.getRadius() + cb.getRadius();
            const float distSq = dx * dx + dy * dy;
            if (distSq >= r * r) return false;         // no overlap

            const float dist = std::sqrt(distSq);
            if (dist > 0.0001f) {
                out.nx = dx / dist;
                out.ny = dy / dist;
                out.penetration = r - dist;
            } else {
                // Perfectly concentric: pick an arbitrary axis to avoid divide by zero.
                out.nx = 1.0f;
                out.ny = 0.0f;
                out.penetration = r;
            }
            return true;
        }

        /* 
            ---------------- Box (A) vs Circle (B) ----------------
            Normal points from the box center towards the circle center.
        */
        bool boxVsCircle(const Transform& ta, const BoxCollider& ba, const Transform& tb, const CircleCollider& cb, Contact& out) {
            const float hw = ba.getWidth()  * 0.5f;
            const float hh = ba.getHeight() * 0.5f;

            const float bx = tb.getX();
            const float by = tb.getY();
            const float radius = cb.getRadius();

            // Closest point on the box to the circle center.
            const float clampedX = std::fmax(ta.getX() - hw, std::fmin(bx, ta.getX() + hw));
            const float clampedY = std::fmax(ta.getY() - hh, std::fmin(by, ta.getY() + hh));

            const float dx = bx - clampedX;
            const float dy = by - clampedY;
            const float distSq = dx * dx + dy * dy;

            if (distSq > radius * radius) return false;   // no overlap

            if (distSq > 0.0001f) {
                const float dist = std::sqrt(distSq);
                out.nx = dx / dist;
                out.ny = dy / dist;
                out.penetration = radius - dist;
            } else {
                // Circle center is inside the box: push out along the shallowest axis.
                const float penX = hw + radius - std::fabs(bx - ta.getX());
                const float penY = hh + radius - std::fabs(by - ta.getY());
                if (penX < penY) {
                    out.nx = (bx < ta.getX()) ? -1.0f : 1.0f;
                    out.ny = 0.0f;
                    out.penetration = penX;
                } else {
                    out.nx = 0.0f;
                    out.ny = (by < ta.getY()) ? -1.0f : 1.0f;
                    out.penetration = penY;
                }
            }
            return true;
        }

        // Dispatch by concrete collider types. Tries to fill `out` and returns true
        // when the two shapes actually overlap.
        bool computeContact(const Body& a, const Body& b, Contact& out) {
        
            auto* boxA    = dynamic_cast<BoxCollider*>(a.collider);
            auto* circleA = dynamic_cast<CircleCollider*>(a.collider);
            auto* boxB    = dynamic_cast<BoxCollider*>(b.collider);
            auto* circleB = dynamic_cast<CircleCollider*>(b.collider);

            if (boxA && boxB)       return boxVsBox   (*a.transform, *boxA, *b.transform, *boxB, out);
            if (circleA && circleB) return circleVsCircle(*a.transform, *circleA, *b.transform, *circleB, out);
            if (boxA && circleB)    return boxVsCircle(*a.transform, *boxA, *b.transform, *circleB, out);
            if (circleA && boxB)    return boxVsCircle(*b.transform, *boxB, *a.transform, *circleA, out);

            return false;
        }

        // Reflect a velocity across the contact normal:
        //   v' = v - 2 * (v·n) * n
        void reflect(float& vx, float& vy, float nx, float ny) {
            const float dot = vx * nx + vy * ny;
            vx -= 2.0f * dot * nx;
            vy -= 2.0f * dot * ny;
        }

        // namespace
    }

     void BasicPhysicsSystem::step(const std::vector<Scene*>& scenes) {

        if(aurora::World::instance().getDebugModeOn()) std::printf("[Physics] step, objects visited\n");

        // 1) Gather all collidable entities in one pass.
        std::vector<Body> bodies;
        bodies.reserve(32);

        for (Scene* scene : scenes) {
            if (!scene) continue;
            scene->forEachObject([&bodies](GameObject* obj) {
                if (!obj) return;
                Transform* transform = obj->getComponent<Transform>();
                if (!transform) return;
                Collider* collider = obj->getComponent<BoxCollider>();
                if (!collider) collider = obj->getComponent<CircleCollider>();
                if (!collider) return;
                Body2D* body = obj->getComponent<Body2D>();
                bodies.push_back(Body{ transform, collider, body });
            });
        }

        if(aurora::World::instance().getDebugModeOn()) std::printf("[Physics] collidable bodies = %zu\n", bodies.size());

        // Snapshot id -> Collider* for trigger-exit resolution.
        std::vector<std::pair<int, Collider*>> idToCollider;
        idToCollider.reserve(bodies.size());
        for (const Body& b : bodies) {
            idToCollider.emplace_back(b.collider->getOwner()->getId(), b.collider);
        }

        // Trigger pairs overlapped during THIS step.
        std::set<std::pair<int,int>> current_trigger_pairs;

        // 2) Test every unordered pair once (i < j). Delegate the work per pair.
        for (std::size_t i = 0; i < bodies.size(); ++i) {
            for (std::size_t j = i + 1; j < bodies.size(); ++j) {
                resolvePair(bodies[i], bodies[j], current_trigger_pairs);
            }
        }

        // 3) Fire exits for separated trigger pairs + persist the new set.
        resolveTriggerExits(idToCollider, std::move(current_trigger_pairs));
    }

    /*
    
   
    */

    /*
        findColliderById
        ----------------
        Returns the Collider* whose owner GameObject id matches `id`, or
        nullptr if that body is not part of this step's snapshot. Used when
        resolving onTriggerExit: by the time we detect a pair disappeared, we
        still need both colliders to fire the callback on each side.
    */
    Collider* findColliderById(const std::vector<Body>& bodies, int id) {
        for (const Body& b : bodies) {
            if (b.collider && b.collider->getOwner() &&
                b.collider->getOwner()->getId() == id) {
                return b.collider;
            }
        }
        return nullptr;
    }

    void BasicPhysicsSystem::resolvePair(Body& a, Body& b,
                                         std::set<std::pair<int,int>>& current) {
        // --- cheap filters first -------------------------------------------
        if (a.body == nullptr && b.body == nullptr) return;

        /*
            Respect the layer collision matrix. If these two layers must not
            collide, skip BEFORE overlap tests and BEFORE firing callbacks.
        */
        if (!World::instance().layersCollide(a.collider->getLayer(),
                                             b.collider->getLayer())) {
            return;
        }
        // Geometry pre-test.
        if (!a.collider->overlaps(*b.collider)) return;

        // ===== TRIGGER PAIR: overlap WITHOUT resolution ====================
        if (a.collider->isTrigger() || b.collider->isTrigger()) {
            handleTriggerPair(*a.collider, *b.collider, current);
            return;
        }


        // --- O1: snapshot velocities BEFORE firing the callbacks -----------
        const float aVxBefore = a.body ? a.body->getVelocityX() : 0.0f;
        const float aVyBefore = a.body ? a.body->getVelocityY() : 0.0f;
        const float bVxBefore = b.body ? b.body->getVelocityX() : 0.0f;
        const float bVyBefore = b.body ? b.body->getVelocityY() : 0.0f;

        /* 

        ----------------- Broadcast ------------------------------

            Notify EVERY enabled component on both owners, not just the collider. This lets a ScriptBehaviour (a sibling component on the same entity) receive on_collision_enter without being a collider.

            Order: all components of A first, then all components of B.
         
            NOTE: the collider itself is a Component, so it is included in the loop below;  

        -----------------------------------------------------------
         */

        notifyAllComponentsForCollision(a.collider->getOwner(), *b.collider);
        notifyAllComponentsForCollision(b.collider->getOwner(), *a.collider);

        // --- O1: detect whether each side overrode its velocity ------------
        constexpr float kEps = 1e-5f;
        const bool aOverrode = a.body &&
            (std::fabs(a.body->getVelocityX() - aVxBefore) > kEps ||
             std::fabs(a.body->getVelocityY() - aVyBefore) > kEps);
        const bool bOverrode = b.body &&
            (std::fabs(b.body->getVelocityX() - bVxBefore) > kEps ||
             std::fabs(b.body->getVelocityY() - bVyBefore) > kEps);

        // Contact geometry.
        Contact contact;
        if (!computeContact(a, b, contact)) return;

        // 3) Resolve velocity + position (unchanged logic).
        if (a.body && !a.body->isKinematic()) {
            if (!aOverrode) {
                float vx = a.body->getVelocityX();
                float vy = a.body->getVelocityY();
                reflect(vx, vy, contact.nx, contact.ny);
                a.body->setVelocity(vx, vy);
            }
            a.transform->setPosition(
                a.transform->getX() - contact.nx * contact.penetration,
                a.transform->getY() - contact.ny * contact.penetration);
        }

        if (b.body && !b.body->isKinematic()) {
            if (!bOverrode) {
                float vx = b.body->getVelocityX();
                float vy = b.body->getVelocityY();
                reflect(vx, vy, -contact.nx, -contact.ny);
                b.body->setVelocity(vx, vy);
            }
            b.transform->setPosition(
                b.transform->getX() + contact.nx * contact.penetration,
                b.transform->getY() + contact.ny * contact.penetration);
        }
    }

        void BasicPhysicsSystem::handleTriggerPair(Collider& a, Collider& b,
                                              std::set<std::pair<int,int>>& current) {
        // Owner ids are required to key the pair; bail out safely if missing.
        if (!a.getOwner() || !b.getOwner()) return;

        const int idA = a.getOwner()->getId();
        const int idB = b.getOwner()->getId();

        // Normalize the key so (A,B) and (B,A) map to the same entry.
        const std::pair<int,int> key = (idA < idB)
            ? std::make_pair(idA, idB)
            : std::make_pair(idB, idA);

        // This pair overlaps in the current step -> remember it.
        current.insert(key);

        // Only fire enter callbacks the FIRST step this pair is seen.
        const bool isNew = active_trigger_pairs_.find(key) == active_trigger_pairs_.end();

        if (isNew) {
            // Unity-style broadcast: notify EVERY enabled component on both owners,
            // not just the collider, so a sibling ScriptBehaviour receives
            // on_trigger_enter from Python. Order: all components of A, then all of B.
            // NOTE: the collider is a Component and is included in the loop, so do
            // NOT call a.onTriggerEnter(b) / b.onTriggerEnter(a) explicitly here or
            // the collider's own hook would fire twice.
            notifyAllComponentsForTrigger(a.getOwner(), b);
            notifyAllComponentsForTrigger(b.getOwner(), a);
        }
    }

    void BasicPhysicsSystem::resolveTriggerExits(
        const std::vector<std::pair<int, Collider*>>& idToCollider,
        std::set<std::pair<int,int>>&& current) {

        // Build a temporary vector<Body>-like lookup is not needed: we already
        // have id -> Collider*. Search a helper lambda for readability.
        auto lookup = [&idToCollider](int id) -> Collider* {
            for (const auto& [cid, col] : idToCollider) {
                if (cid == id) return col;
            }
            return nullptr;
        };

        // Pairs that were active before but are NOT active now => exit.
        for (const auto& key : active_trigger_pairs_) {
            if (current.find(key) != current.end()) continue;   // still overlapping

            Collider* ca = lookup(key.first);
            Collider* cb = lookup(key.second);

            // A collider may be gone (destroyed) this step: skip missing sides.
            if (ca && cb) {
                
                // NOTE: same contract — do NOT call ca->onTriggerExit(*cb) here, the
                // loop below already includes the collider itself.
                notifyAllComponentsForTriggerExit(ca->getOwner(), *cb);
                notifyAllComponentsForTriggerExit(cb->getOwner(), *ca);
            }
        }

        // Persist the current set for the next step's enter/exit detection.
        active_trigger_pairs_ = std::move(current);
    }

      void BasicPhysicsSystem::notifyAllComponentsForCollision(GameObject* owner, Component& otherCollider) {
            if (!owner) return;
            for (Component* comp : owner->getComponents<Component>()) {
                if (comp && comp->isEnabled()) {
                    comp->onCollisionEnter(otherCollider);
                }
            }
        }

        void BasicPhysicsSystem::notifyAllComponentsForTrigger(GameObject* owner, Component& otherCollider) {
            if (!owner) return;
            for (Component* comp : owner->getComponents<Component>()) {
                if (comp && comp->isEnabled()) {
                    comp->onTriggerEnter(otherCollider);
                }
            }
        }

        void BasicPhysicsSystem::notifyAllComponentsForTriggerExit(GameObject* owner, Component& otherCollider) {
            if (!owner) return;
            for (Component* comp : owner->getComponents<Component>()) {
                if (comp && comp->isEnabled()) {
                    comp->onTriggerExit(otherCollider);
                }
            }
        }
        // end the namespace
}