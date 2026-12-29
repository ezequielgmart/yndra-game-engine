// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once
#include "components/component_base.h"
#include "systems/render/render_types.h"

/*
 * ShapeRender
 * -----------
 * Draws an axis-aligned rectangle (a "square") without needing a texture.
 *
 * Two modes:
 *   - filled = true  : solid fill with `color_` (a background color).
 *   - filled = false : outline only with `color_`, interior untouched
 *                      (no background).
 *
 * CONVENTION (matches SpriteRender / BoxCollider):
 *   - Position is NOT stored here; the owner's Transform is the source of truth.
 *   - width/height are the FULL size of the rectangle, NOT half-extents.
 *   - The rectangle is drawn CENTERED on the Transform position.
 *   - No drawing happens here; RenderSystem reads this component and delegates
 *     to IRenderer::drawRect().
 *
 * Defaults: size 0x0, opaque white color, filled = true.
 */
namespace aurora {

    class GameObject;

    class ShapeRender : public Component {
    public:
        explicit ShapeRender(GameObject* owner);
        ~ShapeRender() override = default;

        // Size: FULL width/height of the rectangle.
        void setWidth(float value)  { width_  = value; }
        void setHeight(float value) { height_ = value; }
        float getWidth()  const     { return width_; }
        float getHeight() const     { return height_; }

        // Color used for the fill (filled=true) or the outline (filled=false).
        void setColor(aurora::Color value) { color_ = value; }
        aurora::Color getColor() const     { return color_; }

        // Toggle between background-filled rectangle and outline-only.
        void setFilled(bool value) { filled_ = value; }
        bool isFilled() const      { return filled_; }

    private:
        float width_{0.0f};
        float height_{0.0f};
        aurora::Color color_{255, 255, 255, 255};
        bool filled_{true};
    };

} // namespace aurora