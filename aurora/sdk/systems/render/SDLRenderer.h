// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once
#include "IRenderer.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>    
#include <cstddef>
#include <unordered_map>
#include <vector>
#include <string>
#include <cstdint>   

class SDLRenderer final : public aurora::IRenderer {
public:
    // IRenderer contract -----------------------------------------------------
    bool init(const char* title, int width, int height) override;
    void shutdown() override;

    bool pumpEvents(aurora::IInput& input) override;

    aurora::TextureHandle createTextureFromMemory(const void* data,
                                                  std::size_t size) override;
    void destroyTexture(aurora::TextureHandle tex) override;


    // -- Fonts -----------------------------------------------------------------
    aurora::FontHandle createFontFromMemory(const void* data,
                                            std::size_t size,
                                            int fontSize) override;
    void destroyFont(aurora::FontHandle font) override;

    // -- Text to Texture (cached) ------------------------------------------------
    aurora::TextureHandle getTextTexture(aurora::FontHandle font,
                                         const std::string& text,
                                         aurora::Color tint) override;
    void measureText(aurora::TextureHandle textTex,
                     int& outW, int& outH) override;
    
    // ----------------------------------------
    
    void drawSprite(aurora::TextureHandle tex,
                    aurora::Rect src,
                    aurora::Rect dst,
                    float rotation,
                    aurora::Color tint) override;

    void drawColliderRect(float x, float y,
                          float left, float top,
                          float right, float bottom,
                          aurora::Color tint) override;

    void drawColliderCircle(float cx, float cy, float radius,
                            aurora::Color tint) override;

    void drawRect(aurora::Rect dst, aurora::Color tint, bool filled) override;

    void beginFrame() override;
    void clear(aurora::Color c) override;
    void endFrame() override;

private:
    SDL_Window*   window_   = nullptr;
    SDL_Renderer* renderer_ = nullptr;

    // Maps engine handles to real SDL textures. This is the ONLY texture
    // map the renderer needs; caching by path belongs to the
    // ResourceManager (the renderer never sees paths).
    std::unordered_map<aurora::TextureHandle, SDL_Texture*> texturePool;

    std::vector<aurora::TextureHandle> freeHandles_;  // recycled ids
    aurora::TextureHandle nextHandle_ = 1;            // 0 = invalid handle

    // ---- Font pool -----------------------------------------------------------
    // Same pattern as texturePool, kept SEPARATE so that the handle id spaces
    // do not overlap (see Decision C in the design): a FontHandle is never
    // confused with a TextureHandle even though both are uint32_t.
    std::unordered_map<aurora::FontHandle, TTF_Font*> fontPool;
    std::vector<aurora::FontHandle> freeFontHandles_;
    aurora::FontHandle nextFontHandle_ = 1;

    // We pack the (r,g,b,a) color into a single uint32_t so the whole key is a
    // plain POD tuple — cheap to hash and compare.
    using TextTexKey = std::tuple<std::string, aurora::FontHandle, uint32_t>;
    std::unordered_map<std::string, aurora::TextureHandle> textTextureCache;

    
    // Small helper: pack aurora::Color (four uint8_t) into one uint32_t.
    // The byte order does not matter for equality as long as we are consistent.
    static uint32_t packColor(aurora::Color c) {
        return  (uint32_t(c.r) << 24) |
                (uint32_t(c.g) << 16) |
                (uint32_t(c.b) <<  8) |
                 uint32_t(c.a);
    }

    static std::string makeTextTexKey(const std::string& text,
                                      aurora::FontHandle font,
                                      uint32_t packedColor) {
        return text + "|" + std::to_string(font) + "|" + std::to_string(packedColor);
    }
};