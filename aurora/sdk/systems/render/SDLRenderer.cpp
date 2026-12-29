// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "SDLRenderer.h"   
#include <SDL2/SDL_image.h>     
#include <SDL2/SDL_ttf.h>       
#include <cstdlib>             
#include <cstring>              
#include <cstdio>              
#include <iostream>

// -----------------------------------------------------------------------------
// Texture upload
// -----------------------------------------------------------------------------
aurora::TextureHandle SDLRenderer::createTextureFromMemory(const void* data,
                                                           std::size_t size) {
    if (!data || size == 0 || !renderer_) return 0;

    // Wrap the caller-owned bytes in an SDL_RWops over const memory.
    // SDL_RWFromConstMem does NOT copy: 'data' must stay alive during the call.
    // Safe here: the ResourceManager's std::vector outlives this function and
    // IMG_LoadTexture_RW decodes synchronously.
    SDL_RWops* rw = SDL_RWFromConstMem(data, static_cast<int>(size));
    if (!rw) return 0;

    // freesrc = 1: let SDL close the RWops for us on success.
    SDL_Texture* tex = IMG_LoadTexture_RW(renderer_, rw, 1);
    if (!tex) {
        // On failure SDL does NOT free the RWops, so we must.
        SDL_RWclose(rw);
        return 0;
    }

    // Allocate a recycled handle or a brand new one.
    aurora::TextureHandle handle = 0;
    if (!freeHandles_.empty()) {
        handle = freeHandles_.back();
        freeHandles_.pop_back();
    } else {
        handle = nextHandle_++;
    }

    texturePool[handle] = tex;
    return handle;
}

void SDLRenderer::destroyTexture(aurora::TextureHandle handle) {
    auto it = texturePool.find(handle);
    if (it == texturePool.end()) return;   // unknown handle: ignore silently

    if (it->second) SDL_DestroyTexture(it->second);
    texturePool.erase(it);
    freeHandles_.push_back(handle);        // recycle the id for future textures
}

// -----------------------------------------------------------------------------
// Drawing
// -----------------------------------------------------------------------------
void SDLRenderer::drawSprite(aurora::TextureHandle tex,
                             aurora::Rect src,
                             aurora::Rect dst,
                             float rotation,
                             aurora::Color tint) {
    if (!renderer_) return;

    auto it = texturePool.find(tex);
    if (it == texturePool.end() || !it->second) return;

    SDL_Texture* t = it->second;

    // Empty source rect (w/h <= 0) means "draw the full texture". The backend
    // knows the real pixel size, so the game never hard-codes atlas dimensions.
    int fullW = 0, fullH = 0;
    SDL_QueryTexture(t, nullptr, nullptr, &fullW, &fullH);

    SDL_Rect s{ static_cast<int>(src.x), static_cast<int>(src.y),
                src.w > 0.f ? static_cast<int>(src.w) : fullW,
                src.h > 0.f ? static_cast<int>(src.h) : fullH };
    SDL_Rect d{ static_cast<int>(dst.x), static_cast<int>(dst.y),
                static_cast<int>(dst.w), static_cast<int>(dst.h) };

    SDL_SetTextureColorMod(t, tint.r, tint.g, tint.b);
    SDL_SetTextureAlphaMod(t, tint.a);

    // IRenderer documents rotation in radians; SDL expects degrees.
    SDL_RenderCopyEx(renderer_, t, &s, &d,
                     rotation * (180.0f / 3.14159265f),
                     nullptr, SDL_FLIP_NONE);
}

void SDLRenderer::drawColliderRect(float x, float y,
                                   float left, float top,
                                   float right, float bottom,
                                   aurora::Color tint) {
    if (!renderer_) return;

    SDL_Rect box{
        static_cast<int>(x + left),
        static_cast<int>(y + top),
        static_cast<int>(right - left),
        static_cast<int>(bottom - top)
    };

    SDL_SetRenderDrawColor(renderer_, tint.r, tint.g, tint.b, tint.a);
    SDL_RenderDrawRect(renderer_, &box);
}

void SDLRenderer::drawRect(aurora::Rect dst, aurora::Color tint, bool filled) {
    if (!renderer_) return;

    // Convert the engine Rect into an SDL_Rect in logical canvas coordinates.
    // SDL_RenderSetLogicalSize scales it to the real window, so the rectangle
    // automatically follows the screen in Release fullscreen as well.
    SDL_Rect box{
        static_cast<int>(dst.x),
        static_cast<int>(dst.y),
        static_cast<int>(dst.w),
        static_cast<int>(dst.h)
    };

    // Apply alpha blending so a translucent tint works for both modes.
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer_, tint.r, tint.g, tint.b, tint.a);

    if (filled) {
        SDL_RenderFillRect(renderer_, &box);   // solid background color
    } else {
        SDL_RenderDrawRect(renderer_, &box);   // outline only, no fill
    }
}

void SDLRenderer::drawColliderCircle(float cx, float cy, float radius,
                                     aurora::Color tint) {
    if (!renderer_) return;

    SDL_SetRenderDrawColor(renderer_, tint.r, tint.g, tint.b, tint.a);

    const float diameter = (radius * 2);
    float x = (radius - 1.00f);
    float y = 0.00f;
    float tx = 1.00f;
    float ty = 1.00f;
    float error = (tx - diameter);

    while (x >= y) {
        SDL_RenderDrawPoint(renderer_, static_cast<int>(cx + x), static_cast<int>(cy - y));
        SDL_RenderDrawPoint(renderer_, static_cast<int>(cx + x), static_cast<int>(cy + y));
        SDL_RenderDrawPoint(renderer_, static_cast<int>(cx - x), static_cast<int>(cy - y));
        SDL_RenderDrawPoint(renderer_, static_cast<int>(cx - x), static_cast<int>(cy + y));
        SDL_RenderDrawPoint(renderer_, static_cast<int>(cx + y), static_cast<int>(cy - x));
        SDL_RenderDrawPoint(renderer_, static_cast<int>(cx + y), static_cast<int>(cy + x));
        SDL_RenderDrawPoint(renderer_, static_cast<int>(cx - y), static_cast<int>(cy - x));
        SDL_RenderDrawPoint(renderer_, static_cast<int>(cx - y), static_cast<int>(cy + x));

        if (error <= 0.00f) { ++y; error += ty; ty += 2.00f; }
        if (error >  0.00f) { --x; tx += 2.00f; error += (tx - diameter); }
    }
}

// -----------------------------------------------------------------------------
// Lifecycle
// -----------------------------------------------------------------------------
bool SDLRenderer::init(const char* title, int width, int height) {
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");

    // Remember the design resolution (from project.json). SDL will scale the
    // logical canvas to whatever real size the window/output ends up having,
    // keeping the aspect ratio and adding letterbox bars when they differ.
    int logicalWidth_  = width;
    int logicalHeight_ = height;

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
        return false;
    }

    if (TTF_Init() != 0) {
        std::cerr << "TTF_Init failed: " << TTF_GetError() << '\n';
        TTF_Quit();
        SDL_Quit();
        return false;
    }

    window_ = SDL_CreateWindow(title,
                               SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                               width, height, SDL_WINDOW_SHOWN);
    if (!window_) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << '\n';
        SDL_Quit();
        return false;
    }

    renderer_ = SDL_CreateRenderer(window_, -1,
                                   SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer_) {
        std::cerr << "SDL_CreateRenderer failed: " << SDL_GetError() << '\n';
        SDL_DestroyWindow(window_);
        window_ = nullptr;
        TTF_Quit();
        SDL_Quit();
        return false;
    }

    // Enable automatic scaling of the logical canvas to the real window size.
    // All gameplay code keeps drawing in logical coordinates (e.g. 900x900)
    // and SDL maps that to the actual framebuffer, centered, with letterbox.
    SDL_RenderSetLogicalSize(renderer_, logicalWidth_, logicalHeight_);

#ifdef AURORA_RELEASE
    // Release builds should take the whole screen. FULLSCREEN_DESKTOP uses the
    // current display resolution (no video mode change), so it works on any
    // monitor/VMs and pairs with the logical-size scaling above to fill the
    // screen without distorting the game.
    if (SDL_SetWindowFullscreen(window_, SDL_WINDOW_FULLSCREEN_DESKTOP) != 0) {
        std::cerr << "SDL_SetWindowFullscreen failed: " << SDL_GetError() << '\n';
        // Not fatal: the window stays at the design size.
    }
#endif

    return true;
}
// -----------------------------------------------------------------------------
// Font management
// -----------------------------------------------------------------------------
aurora::FontHandle SDLRenderer::createFontFromMemory(const void* data,
                                                     std::size_t size,
                                                     int fontSize) {
    if (!data || size == 0 || fontSize <= 0 || !renderer_) return 0;

    // The SDL_RWops created from CONST memory does NOT copy the bytes — it only
    // holds a pointer to the caller's buffer. TTF_OpenFontRW takes OWNERSHIP of
    // the RWops and keeps reading from it over the lifetime of the TTF_Font, so
    // the underlying bytes MUST remain valid for that lifetime.
    //
    // To remove that requirement from the caller (ResourcesManager frees its
    // buffer right after this call), we COPY the bytes into a fresh buffer
    // owned by the RWops. We use SDL_RWFromConstMem on the ORIGINAL data, then
    // copy that into SDL_AllocRW-backed memory... but SDL does not expose a
    // "from const mem, take ownership" helper. The simplest safe pattern is:
    //
    //   1) malloc a copy of the bytes;
    //   2) build a RWops that frees the copy on close;
    //   3) hand the RWops to TTF_OpenFontRW (freesrc=1 — closes it for us on success).
    //
    // That is what SDL_RWFromMem does NOT do (SDL_RWFromMem does own the
    // buffer, but then we would be the ones responsible for the free AFTER
    // TTF_OpenFontRW, which is fragile). So we do the malloc + RWops manually.

    void* copy = std::malloc(size);
    if (!copy) return 0;
    std::memcpy(copy, data, size);

    // SDL_RWFromMem takes ownership of `copy`: the RWops will free it on close
    // (freesrc=1 below). 
    SDL_RWops* rw = SDL_RWFromMem(copy, static_cast<int>(size));
    if (!rw) {
        std::free(copy);
        return 0;
    }


    TTF_Font* font = TTF_OpenFontRW(rw, /*freesrc=*/1, fontSize);
    if (!font) {
        SDL_RWclose(rw);
        return 0;
    }

    // Allocate a recycled handle or a brand new one.
    aurora::FontHandle handle = 0;
    if (!freeFontHandles_.empty()) {
        handle = freeFontHandles_.back();
        freeFontHandles_.pop_back();
    } else {
        handle = nextFontHandle_++;
    }

    fontPool[handle] = font;
    return handle;
}

void SDLRenderer::destroyFont(aurora::FontHandle handle) {
    auto it = fontPool.find(handle);
    if (it == fontPool.end()) return;    // unknown handle: ignore silently

    if (it->second) TTF_CloseFont(it->second);
    fontPool.erase(it);
    freeFontHandles_.push_back(handle);  // recycle the id for future fonts
}

// -----------------------------------------------------------------------------
// Text rendering (rasterize a string into a cached texture)
// -----------------------------------------------------------------------------
aurora::TextureHandle SDLRenderer::getTextTexture(aurora::FontHandle fontHandle,
                                                  const std::string& text,
                                                  aurora::Color tint) {
    if (!renderer_ || text.empty()) return 0;

    // 1) Cache lookup. Same (text, font, color) triple → same handle, no
    // rasterization. This is the hot-path win: a score HUD calling this every
    // frame resolves via the hash map in O(1) with no FreeType work.
    const uint32_t packed = packColor(tint);
    const std::string key = makeTextTexKey(text, fontHandle, packed);
    auto it = textTextureCache.find(key);
    
    if (it != textTextureCache.end()) {
        // Sanity check: the handle must still exist in the texture pool. If it
        // was explicitly destroyed through destroyTexture(), the entry is
        // stale; drop it from the cache and fall through to re-rasterize.
        if (texturePool.find(it->second) != texturePool.end()) {
            return it->second;
        }
        textTextureCache.erase(it);
    }

    // 2) Resolve the TTF_Font* from the handle.
    auto fit = fontPool.find(fontHandle);
    if (fit == fontPool.end() || !fit->second) return 0;
    TTF_Font* font = fit->second;

    // 3) Rasterize the text to an RGBA surface. TTF_RenderText_Blended gives
    //    anti-aliased glyphs (green channel used as alpha), which then becomes
    //    the pixel data uploaded to a texture. The RGBA variant produces a
    //    straight-alpha bitmap suitable for SDL_TEXTUREACCESS_STATIC.
    //
    //    Note: SDL_ttf's Render* functions use the font's own color, NOT the
    //    texture tint. We apply `tint` at DRAW TIME via SDL_SetTextureColorMod
    //    in drawSprite(). So the surface we build here is technically "white
    //    glyphs with alpha", and the color modulation in drawSprite tints them.
    //    But because we want the cache key to include the color (Decision X),
    //    we can instead bake the color INTO the surface here — that keeps
    //    identical text with different tints as separate cache entries. Either
    //    choice works; baking is what the TODO asks for ("(text, fontPath,
    //    fontSize, color)"), and it avoids one SDL call at draw time.
    SDL_Color sdlColor{ tint.r, tint.g, tint.b, tint.a };
    SDL_Surface* surface = TTF_RenderUTF8_Blended(font, text.c_str(), sdlColor);
    if (!surface) {
        // TTF_GetError() carries the reason (missing glyph, out of memory, ...).
        std::fprintf(stderr, "[SDLRenderer] TTF_RenderUTF8_Blended failed: %s\n",
                     TTF_GetError());
        return 0;
    }

    // 4) Upload to a texture. SDL_CreateTextureFromSurface derives the texture
    //    format from the surface's format, so we do not need to guess.
    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer_, surface);
    SDL_FreeSurface(surface);   // surface is transient; texture owns a GPU copy

    if (!tex) {
        std::fprintf(stderr, "[SDLRenderer] SDL_CreateTextureFromSurface failed: %s\n",
                     SDL_GetError());
        return 0;
    }

    // 5) Allocate a TextureHandle in the normal pool so the caller can draw it
    //    and destroy it with the standard API.
    aurora::TextureHandle textureHandle = 0;
    if (!freeHandles_.empty()) {
        textureHandle = freeHandles_.back();
        freeHandles_.pop_back();
    } else {
        textureHandle = nextHandle_++;
    }
    texturePool[textureHandle] = tex;

    // 6) Store in the cache and return.
    textTextureCache.emplace(key, textureHandle);
    return textureHandle;
}

void SDLRenderer::measureText(aurora::TextureHandle textTex,
                              int& outW, int& outH) {
    // Default to zero so the caller can detect a bad handle without an extra
    // bool return.
    outW = 0;
    outH = 0;

    if (!renderer_ || textTex == 0) return;

    auto it = texturePool.find(textTex);
    if (it == texturePool.end() || !it->second) return;

    // SDL_QueryTexture is the backend's authoritative answer for the natural
    // pixel size of a text-texture (it already reflects the rendered glyph
    // coverage). No extra SDL_ttf call is needed.
    int w = 0, h = 0;
    if (SDL_QueryTexture(it->second, nullptr, nullptr, &w, &h) == 0) {
        outW = w;
        outH = h;
    }
}

void SDLRenderer::shutdown() {
    // Destroy every GPU texture first, then the renderer, then the window.
    for (auto& [handle, tex] : texturePool) {
        if (tex) SDL_DestroyTexture(tex);
    }
    texturePool.clear();
    freeHandles_.clear();
    nextHandle_ = 1;

    textTextureCache.clear();

   for (auto& [handle, font] : fontPool) {
        if (font) TTF_CloseFont(font);
    }
    fontPool.clear();
    freeFontHandles_.clear();
    nextFontHandle_ = 1;

    if (renderer_) { SDL_DestroyRenderer(renderer_); renderer_ = nullptr; }
    if (window_)   { SDL_DestroyWindow(window_);     window_   = nullptr; }

    TTF_Quit();

    SDL_Quit();
}

// -------------------------------------------------------
// Frame loop helpers
// -----------------------------------------------------------------------------
void SDLRenderer::beginFrame() {
    // Placeholder for future per-frame state.
}

void SDLRenderer::clear(aurora::Color c) {
    if (!renderer_) return;
    SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, c.a);
    SDL_RenderClear(renderer_);
}

void SDLRenderer::endFrame() {
    if (!renderer_) return;
    SDL_RenderPresent(renderer_);
}

bool SDLRenderer::pumpEvents(aurora::IInput& input) {
    SDL_Event event;
    bool keepRunning = true;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            keepRunning = false;
        } else {
            input.handleSDLEvent(event);
        }
    }
    return keepRunning;
}