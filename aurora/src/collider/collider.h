
#pragma once
#include "render/IRenderer.h"
#include "game_objs/game_obj.h"
#include "collider_base.h"

namespace aurora { 

    // Axis-aligned 2D box collider attached to a GameObject.
    // The collider is a pure data + debug-render component:
    // it does NOT update logic by itself; the owner drives position sync.

    class Box2DCollider : public Collider2D { 
        
        protected:

            GameObject& owner_;   // cannot be null, no changes 

            // Box extents relative to the collider origin (x, y).
            float left;
            float top;
            float right;
            float bottom;


            // World position. Must be kept in sync with the owner's position
            // (typically inside GameObject::update()).

            float x; // -- this should be the same as the owner
            float y;   // -- this should be the same as the owner

            
            // Non-owning pointer to the renderer used for debug drawing.
            // May be null; all render calls are guarded.
            IRenderer* renderer_ = nullptr; 

        public: 

            // TODO: should render a red box aroung the game object

            // explicit: each person that use this class should build the obj directly, instead of C++ trying to guess and convert data by his own 
            
            // Explicit constructor: callers must build the collider directly.
            
            explicit Box2DCollider(GameObject& owner,
                                   float x, float y,
                                   float left, float top, float right, float bottom,
                                   IRenderer* renderer);

            // destructor does not own owner_ nor renderer_.
            ~Box2DCollider(); 
            
            // Non-copyable: it holds a reference member and a raw pointer.
            Box2DCollider(const Box2DCollider&) = delete;
            Box2DCollider& operator=(const Box2DCollider&) = delete;
            
            // Non-movable for the same reason (reference member).
            Box2DCollider(Box2DCollider&&) = delete;
            Box2DCollider& operator=(Box2DCollider&&) = delete;

            // the logic to detect the collisions
            bool overlaps(const Collider2D& other) const override;
            bool overlapsBox(const Box2DCollider& other) const override;
            bool overlapsCircle(const CircleCollider& other) const override;

            // ---- getters (const: they do not mutate state) ----
            float getX() const override;
            float getY() const override; 
            float getLeft() const;
            float getTop() const;
            float getRight() const;
            float getBottom() const;

            // setters
            void setX(float value);
            void setY(float value);
            void setPosition(float newX, float newY);

            // Draws the collider as a red debug box using renderer_.
            // No-op when renderer_ is null. Intended to be called from the
            // render phase, not from update().
            void render() const;

    };
}