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

namespace aurora { 

    namespace { 

        
        // One entry per collidable entity, gathered once per step.
        struct Body {
            Transform*  transform = nullptr;   // source of truth for position
            Collider*   collider  = nullptr;   // geometry + overlap test
            Body2D*     body      = nullptr;   // null => STATIC (no velocity to reflect)
        };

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
        bodies.reserve(32);  // small scene; avoids a realloc in the common case


        for (Scene* scene : scenes) {
            if (!scene) continue;   // defensive: skip null scene slots

            scene->forEachObject([&bodies](GameObject* obj) {
                if (!obj) return;

                Transform* transform = obj->getComponent<Transform>();
                if (!transform) return;

                // SUBTYPE-AWARE lookup (PaddleCollider : BoxCollider, etc.).
                Collider* collider = obj->findComponent<BoxCollider>();
                if (!collider) collider = obj->findComponent<CircleCollider>();
                if (!collider) return;

                Body2D* body = obj->getComponent<Body2D>();
                bodies.push_back(Body{ transform, collider, body });
            });
        }

        
        // TEMP: how many collidable bodies did we actually collect?
        if(aurora::World::instance().getDebugModeOn()) std::printf("[Physics] collidable bodies = %zu\n", bodies.size());   // TEMP

        // 2) Test every unordered pair once (i < j). Scene is small; O(n^2) is fine.
        for (std::size_t i = 0; i < bodies.size(); ++i) {

            
            for (std::size_t j = i + 1; j < bodies.size(); ++j) {
                
                Body& a = bodies[i];
                Body& b = bodies[j];

                
                if (a.body == nullptr && b.body == nullptr) continue;

                /*
                    Respect the layer collision matrix. If these two
                    layers must not collide, skip the pair BEFORE overlap tests and
                    BEFORE firing callbacks, so no resolution/notification happens.
                    (Default: everything collides, so this passes for all pairs.)
                */
                if (!World::instance().layersCollide(a.collider->getLayer(),
                                                     b.collider->getLayer())) {
                    continue;
                }
                // Cheap pre-test with the colliders' own overlap method.
                if (!a.collider->overlaps(*b.collider)) continue;

                // --- O1: snapshot velocities BEFORE firing the callbacks -------
                // A gameplay component may intentionally REPLACE the velocity in
                // onCollisionEnter (e.g. BallMotor steering by paddle hit point).
                // We remember the "pre" values so we can tell, after the callback,
                // whether the gameplay side already decided the outcome.
                const float aVxBefore = a.body ? a.body->getVelocityX() : 0.0f;
                const float aVyBefore = a.body ? a.body->getVelocityY() : 0.0f;
                const float bVxBefore = b.body ? b.body->getVelocityX() : 0.0f;
                const float bVyBefore = b.body ? b.body->getVelocityY() : 0.0f;

                // Notify BOTH involved colliders (Unity order: A first, then B).
                // Game code may react here (e.g. a brick starting its death timer)
                // but must NOT move positions: that is physics.
                a.collider->onCollisionEnter(*b.collider);
                b.collider->onCollisionEnter(*a.collider);

                // --- O1: detect whether each side overrode its velocity --------
                // Using an epsilon because comparing floats for exact inequality
                // is fragile; setters assign concrete values, but a tiny guard
                // keeps it robust against future numeric tweaks.
                constexpr float kEps = 1e-5f;
                const bool aOverrode = a.body &&
                    (std::fabs(a.body->getVelocityX() - aVxBefore) > kEps ||
                     std::fabs(a.body->getVelocityY() - aVyBefore) > kEps);
                const bool bOverrode = b.body &&
                    (std::fabs(b.body->getVelocityX() - bVxBefore) > kEps ||
                     std::fabs(b.body->getVelocityY() - bVyBefore) > kEps);

                // Compute geometry of the contact.
                Contact contact;
                if (!computeContact(a, b, contact)) continue;

                // 3) Resolve velocity + position.
                //    Normal points A -> B. Whoever is dynamic gets reflected and
                //    pushed out; a static one (body == null) never moves.
                //
                //    IMPORTANT (Paso 4B / O1): if a side overrode its velocity in
                //    the callback, we SKIP its reflection -> the callback "wins".
                //    Position push-out is ALWAYS applied so bodies never stay
                //    overlapped, regardless of who decided the velocity.
                if (a.body && !a.body->isKinematic()) {
                    if (!aOverrode) {
                        float vx = a.body->getVelocityX();
                        float vy = a.body->getVelocityY();
                        reflect(vx, vy, contact.nx, contact.ny);   // push A opposite to B
                        a.body->setVelocity(vx, vy);
                    }
                    // Move A away from B: opposite of the A->B normal (always).
                    a.transform->setPosition(
                        a.transform->getX() - contact.nx * contact.penetration,
                        a.transform->getY() - contact.ny * contact.penetration);
                }

                if (b.body && !b.body->isKinematic()) {
                    if (!bOverrode) {
                        float vx = b.body->getVelocityX();
                        float vy = b.body->getVelocityY();
                        reflect(vx, vy, -contact.nx, -contact.ny); // B moves away from A
                        b.body->setVelocity(vx, vy);
                    }
                    // Move B away from A: along the A->B normal (always).
                    b.transform->setPosition(
                        b.transform->getX() + contact.nx * contact.penetration,
                        b.transform->getY() + contact.ny * contact.penetration);
                }
            }
        }

}
}