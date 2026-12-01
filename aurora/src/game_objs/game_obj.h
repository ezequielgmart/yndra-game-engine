#pragma once
#include <string>
#include "render/IRenderer.h"
#include "input/IInput.h"
// #include <vector>

// Forward declare to avoid a heavy include in the header.
class Box2DCollider;
class CircleCollider; 

// ------------------ IMPORTANT NOTES ------------------------------------ 

// game_obj.h does NOT include collider_base.h, it only forward-declares Collider2D. A Collider2D* pointer/return type only needs a forward-declaration, so it compiles. But if any .cpp uses getCollider() to call overlaps(...), that .cpp must include collider_base.h. game.cpp already includes collider.h, which in turn brings in collider_base.h.

// name collision: Player and Ball declare their own std::unique_ptr collider_ / std::unique_ptr collider_, which hides the base class's collider_. This is intentional and does not break anything as long as you register the collider in onInit()


// ------------------ END ------------------------------------

namespace aurora {

    class Collider2D;   // <-- Added base type shared by all colliders

    class GameObject { 

        protected: 

            // All floats are zero-initialized to avoid undefined values.
            float real_width = 0.0f; //on pixels
            float real_height = 0.0f; //on pixels

            float expected_width = 0.0f; // on pixels
            float expected_height = 0.0f; // on pixels
            float x = 0.0f; 
            float y = 0.0f;   
            
            // Path to the player/paddle sprite asset.
            const std::string entity_sprite; 

            
            // Handle to the loaded texture. Value 0 means "not loaded yet".
            TextureHandle entityTex_ = 0;

            IRenderer* renderer_ = nullptr; 
            IInput* input_ = nullptr; 

            // Single polymorphic collider. NOT owned; the derived class owns it
            // through its own std::unique_ptr and only registers a raw pointer here.
            Collider2D* collider_ = nullptr;
            
        public: 

            // Constructor now receives the sprite path and the renderer.
            GameObject(const std::string& entity_sprite, IRenderer* renderer, IInput* input);

            // Destructor MUST be virtual when used as a base class,
            // otherwise deleting through a GameObject* is undefined behavior.
            virtual ~GameObject(); 

             // getters
            float getX() const;
            float getY() const;
            float getRealHeight() const;
            float getRealWidth() const;
            float getExpectedHeight() const;
            float getExpectedWidth() const;
            
            // Getter so Game (or any system) can query the collider without
            // knowing the concrete type.
            Collider2D* getCollider() const { return collider_; }

            // setters
            void setX(float value);
            void setY(float value);
            void setPosition(float newX, float newY);
            // A single setter for any collider type (box or circle).
            // Uses the polymorphic Collider2D* base; concrete colliders are
            // only forward-declared here, so no derived overload is allowed.
            void setCollider(Collider2D* c) { collider_ = c; }
         

            void setRealWidth(float value);
            void setRealHeight(float value);

            void setExpectedWidth(float value);
            void setExpectedHeight(float value);
            
            void selfDraw(); 
            // bool aabbOverlap(a, b);


            /*
            * IMPORTANT: 
            *
            * ---- virtual so derived classes (Player, Ball...) can override.--- 
            *
            * Called by Game when this object's collider overlaps another's.
            * Default is a no-op; derived classes override to react (bounce,
            * break, score, etc.). `other` identifies WHAT we hit; `otherCollider`
            * gives us its geometry so we can decide the side of impact.
            * NOTE: onCollision is virtual with an empty default implementation. A Player does not define anything and inherits the no-op; only [Ball for this case] overrides it. This is consistent with onInit/onUpdate and does not break existing objects.
            * 
            * --------------------------------------------------------------------------
            */
            virtual void onInit();    // initial state
            virtual void onUpdate();  // per-frame actions
            virtual void onCollision(GameObject& other, Collider2D& otherCollider); // Called by Game when this object's collider overlaps another's

            
    }; 
}