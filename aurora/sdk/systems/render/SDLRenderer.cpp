#include "SDLRenderer.h"          
#include <SDL2/SDL_image.h>     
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
    
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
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
        SDL_Quit();
        return false;
    }

    return true;
}

void SDLRenderer::shutdown() {
    // Destroy every GPU texture first, then the renderer, then the window.
    for (auto& [handle, tex] : texturePool) {
        if (tex) SDL_DestroyTexture(tex);
    }
    texturePool.clear();
    freeHandles_.clear();
    nextHandle_ = 1;

    if (renderer_) { SDL_DestroyRenderer(renderer_); renderer_ = nullptr; }
    if (window_)   { SDL_DestroyWindow(window_);     window_   = nullptr; }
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