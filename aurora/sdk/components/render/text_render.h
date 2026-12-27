// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once
#include "components/component_base.h"
#include "systems/render/render_types.h"    
#include <string>

/*
 * TextRenderer
 * ------------
 * Stores the data needed to render text. It holds the TEXT plus the
 * display attributes (font, size, color), nothing else.
 *
 * CONVENTION (matches SpriteRender):
 *   - Position is NOT stored here. The Transform of the owner is the single
 *     source of truth for where the text is drawn.
 *   - `font_key_` is a LOGICAL key from the resource system (e.g. "fonts/Roboto"),
 *     NOT a filesystem path. The ResourceManager resolves the logical key to
 *     bytes (disk in dev mode, packed .data in release) just like it does for
 *     SpriteRender::sprite_path_.
 *   - The pixel size of the rendered text is NOT stored here either. The
 *     renderer queries it (TTF_SizeText) whenever it needs to lay out the
 *     text on screen, so changing text/font/size automatically updates the
 *     dimensions without any extra state on this component.
 *   - No drawing happens here. A future RenderSystem (step 5) reads this
 *     component and delegates to the backend.
 *
 * Defaults:
 *   text_      = ""         (empty text is a valid, no-op draw)
 *   font_key_  = ""         (unset; RenderSystem should skip if empty)
 *   font_size_ = 16         (safe readable fallback)
 *   color_     = opaque white (255,255,255,255)
 */
namespace aurora {

    class GameObject;   // forward declaration; component_base already pulls the real one via the .cpp

    class TextRenderer : public Component {

        public:

            explicit TextRenderer(GameObject* owner);

            ~TextRenderer() override = default;

            // ---- Text ---------------------------------------------------------
            // Inline: trivial copy of std::string, no reason to pay a call.
            void setText(const std::string& value) { text_ = value; }
            const std::string& getText() const     { return text_; }

            // ---- Font logical key (NOT a path) --------------------------------
            // The engine's ResourceManager resolves this key to the actual font
            // bytes. Same contract as SpriteRender::sprite_path_.
            void setFontKey(const std::string& key) { font_key_ = key; }
            const std::string& getFontKey() const   { return font_key_; }

            // ---- Font size (point size passed to TTF_OpenFont) ----------------
            // Inline: trivially copyable int, no cost. Negative or zero is
            // accepted by the setter but the renderer will reject it at load
            // time — validation belongs where the resource lives, not here.
            void setFontSize(int value)       { font_size_ = value; }
            int  getFontSize() const          { return font_size_; }

            // ---- Color (RGBA tint applied at draw time) -----------------------
            // Passed as a value: aurora::Color is a trivially copyable POD.
            void setColor(aurora::Color value) { color_ = value; }
            aurora::Color getColor() const     { return color_; }

            void onInit() override;


        private:

            std::string   text_;                       // displayed text
            std::string   font_key_;                   // logical font key, e.g. "fonts/Roboto"
            int           font_size_{16};              // point size for TTF_OpenFont
            aurora::Color color_{255, 255, 255, 255};  // RGBA tint, defaults to opaque white
    };

} // namespace aurora