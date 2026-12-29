// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

#include "systems/input/IInput.h"        // needs the IInput contract for pumpEvents
#include "render_types.h" // Color, Rect, TextureHandle

// NOTE: this header must NOT include resource_manager.h. The renderer does not
// depend on the resource manager; the dependency goes the other way. Breaking
// that include also breaks the header cycle.

namespace aurora {

    class IRenderer {
    public:
        virtual ~IRenderer() = default;

        virtual bool init(const char* title, int width, int height) = 0;
        virtual void shutdown() = 0;

        // Creates a texture from ALREADY-ENCODED image bytes (PNG/BMP) in memory.
        // The renderer decodes, uploads to GPU and frees internal resources.
        // The caller owns 'data' and must keep it alive during the call.
        virtual TextureHandle createTextureFromMemory(const void* data,
                                                      std::size_t size) = 0;

        // Frees the GPU resource behind a handle.
        virtual void destroyTexture(TextureHandle tex) = 0;

        virtual FontHandle createFontFromMemory(const void* data,
                                            std::size_t size,
                                            int fontSize) = 0;

        virtual TextureHandle getTextTexture(FontHandle font,
                                             const std::string& text,
                                             Color tint) = 0;
        
        virtual void measureText(TextureHandle textTex,
                                 int& outW, int& outH) = 0;
                                            
        virtual void destroyFont(FontHandle font) = 0;

        virtual void beginFrame() = 0;
        virtual void clear(Color c) = 0;

        virtual void drawSprite(TextureHandle tex,
                                Rect src,
                                Rect dst,
                                float rotation = 0.f,
                                Color tint = {255, 255, 255, 255}) = 0;

        virtual void drawColliderRect(float x, float y,
                                      float left, float top,
                                      float right, float bottom,
                                      Color tint = {255, 0, 0, 255}) = 0;

        virtual void drawColliderCircle(float cx, float cy, float radius,
                                        Color tint = {255, 0, 0, 255}) = 0;

        virtual void drawRect(Rect dst, Color tint, bool filled) = 0;

        virtual void endFrame() = 0;
        virtual bool pumpEvents(IInput& input) = 0;
    };

} // namespace aurora