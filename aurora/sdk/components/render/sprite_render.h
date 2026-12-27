// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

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

            // Inline: stored as a stable logical key, not a disk path.
            void setSpritePath(const std::string& logicalKey) { sprite_path_ = logicalKey; }
            const std::string& getSpritePath() const { return sprite_path_; }

            // Defined in sprite_render.cpp.
            void setWidth(float value);
            void setHeight(float value);
            float getWidth()  const { return width_; }
            float getHeight() const { return height_; } 
            


        private: 

        std::string sprite_path_;     // logical texture key
        float width_{0.0f};           // FULL width (not half-extent)
        float height_{0.0f};          // FULL height (not half-extent)


    };
}