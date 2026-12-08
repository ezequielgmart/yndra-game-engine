#pragma once
#include "components/component_base.h"
#include <string>

    /*
     * SpriteRender
     * ------------
     * Stores the sprite to draw (asset path) and its draw size.
     *
     * CONVENTION (must match BoxCollider):
     *   The sprite is drawn CENTERED on the owner's Transform position.
     *   `width` / `height` are the FULL draw size (not half-extents).
     *   Whoever renders (RenderSystem, Paso 7) converts center -> top-left:
     *       drawX = position.x - width  * 0.5f;
     *       drawY = position.y - height * 0.5f;
     *
     * This component does NOT store a position. The Transform is the single
     * source of truth, exactly like Collider. No drawing happens here yet.
     */
namespace aurora { 

    class GameObject; 

    class SpriteRender : public Component { 

        public: 

            explicit SpriteRender(GameObject* owner);

            ~SpriteRender() override = default;

            void setSpritePath(std::string value); 
            void setWidth(float value); 
            void setHeight(float value); 

            std::string getSpritePath() const { return sprite_path; } 

            float getWidth() const { return width; }
            float getHeight() const { return height; } 

        private: 

            std::string sprite_path; 
            float width{0.0f}; 
            float height{.0f}; 


    };
}