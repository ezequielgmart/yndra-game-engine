#pragma once
#include "render/IRenderer.h"
#include "game_objs/game_obj.h"   

namespace aurora { 

    // Circular 2D collider attached to a GameObject.
    // Mirror of Box2DCollider: this is a pure data + debug-render component.
    // It does NOT update logic by itself; the owner drives position sync.

    class CircleCollider : public Collider2D { 
        
        protected:

            GameObject& owner_;   // cannot be null, no changes 

            // World position of the circle's center. Must be kept in sync
            // with the owner's position (typically inside GameObject update).
            float x; // -- this should be the same as the owner
            float y; // -- this should be the same as the owner

            // Circle radius in pixels.
            float radius;

            // Non-owning pointer to the renderer used for debug drawing.
            // May be null; all render calls are guarded.
            IRenderer* renderer_ = nullptr; 

        public: 

            // TODO: should render a red circle around the game object

            // Explicit constructor: callers must build the collider directly.
            explicit CircleCollider(GameObject& owner,
                                    float x, float y,
                                    float radius,
                                    IRenderer* renderer);

            // destructor does not own owner_ nor renderer_.
            ~CircleCollider(); 
            
            // Non-copyable: it holds a reference member and a raw pointer.
            CircleCollider(const CircleCollider&) = delete;
            CircleCollider& operator=(const CircleCollider&) = delete;
            
            // Non-movable for the same reason (reference member).
            CircleCollider(CircleCollider&&) = delete;
            CircleCollider& operator=(CircleCollider&&) = delete;

            // ---- getters (const: they do not mutate state) ----
            float getX() const override;
            float getY() const override;
            float getRadius() const;

            // setters
            void setX(float value);
            void setY(float value);
            void setPosition(float newX, float newY);
            void setRadius(float value);

            // Draws the collider as a red debug circle using renderer_.
            // No-op when renderer_ is null. Intended to be called from the
            // render phase, not from update().
            void render() const;

            
            bool overlaps(const Collider2D& other) const override;
            bool overlapsBox(const Box2DCollider& other) const override;
            bool overlapsCircle(const CircleCollider& other) const override;

    };
}