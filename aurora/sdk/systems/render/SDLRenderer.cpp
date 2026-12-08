#include "SDLRenderer.h"
#include <SDL2/SDL_image.h>
#include <iostream>

aurora::TextureHandle SDLRenderer::loadTexture(const std::string& path) {
    if (!r) {
        std::cerr << "loadTexture: renderer not initialized\n";
        return 0;
    }

    auto cached = textureByPath.find(path);
    if (cached != textureByPath.end()) return cached->second;

    SDL_Surface* surface = IMG_Load(path.c_str());
    if (!surface) {
        std::cerr << "IMG_Load failed (" << path << "): " << IMG_GetError() << '\n';
        return 0;
    }

    SDL_Texture* texture = SDL_CreateTextureFromSurface(r, surface);
    SDL_FreeSurface(surface);

    if (!texture) {
        std::cerr << "SDL_CreateTextureFromSurface failed: " << SDL_GetError() << '\n';
        return 0;
    }

    static aurora::TextureHandle nextHandle = 1;
    aurora::TextureHandle handle = nextHandle++;

    texturePool[handle] = texture;
    textureByPath[path] = handle;

    return handle;
}

void SDLRenderer::drawSprite(aurora::TextureHandle tex,
                             aurora::Rect src,
                             aurora::Rect dst,
                             float rotation,
                             aurora::Color tint) {
    auto it = texturePool.find(tex);
    if (it == texturePool.end()) return;

    SDL_Texture* t = it->second;

    // If the caller passes an empty source rect (w == 0 || h == 0), draw the
    // FULL texture. The backend knows the real pixel size, so the game layer
    // never has to hard-code atlas dimensions; it just scales to `dst`.
    int fullW = 0, fullH = 0;
    SDL_QueryTexture(t, nullptr, nullptr, &fullW, &fullH);

    SDL_Rect s{ (int)src.x, (int)src.y,
                src.w > 0.f ? (int)src.w : fullW,
                src.h > 0.f ? (int)src.h : fullH };
    SDL_Rect d{ (int)dst.x, (int)dst.y, (int)dst.w, (int)dst.h };

    SDL_SetTextureColorMod(t, tint.r, tint.g, tint.b);

    // NOTE: IRenderer documents rotation in radians, but SDL expects degrees.
    // Convert when rotation is actually used (no-op for rotation == 0).
    SDL_RenderCopyEx(r, t, &s, &d, rotation * (180.0f / 3.14159265f), nullptr, SDL_FLIP_NONE);
}

void SDLRenderer::drawColliderRect(float x,
                                   float y,
                                   float left,
                                   float top,
                                   float right,
                                   float bottom,
                                   aurora::Color tint) {
    if (!r) return;

    SDL_Rect box{
        (int)(x + left),
        (int)(y + top),
        (int)(right - left),
        (int)(bottom - top)
    };

    SDL_SetRenderDrawColor(r, tint.r, tint.g, tint.b, tint.a);
    SDL_RenderDrawRect(r, &box);
}

void SDLRenderer::drawColliderCircle(float cx,
                                     float cy,
                                     float radius,
                                     aurora::Color tint) {
    if (!r) return;

    const float diameter = (radius * 2);

    float x = (radius - 1.00f);
    float y = 0.00f;
    float tx = 1.00f;
    float ty = 1.00f;
    float error = (tx - diameter);

    while (x >= y) {
        SDL_RenderDrawPoint(r, cx + x, cy - y);
        SDL_RenderDrawPoint(r, cx + x, cy + y);
        SDL_RenderDrawPoint(r, cx - x, cy - y);
        SDL_RenderDrawPoint(r, cx - x, cy + y);
        SDL_RenderDrawPoint(r, cx + y, cy - x);
        SDL_RenderDrawPoint(r, cx + y, cy + x);
        SDL_RenderDrawPoint(r, cx - y, cy - x);
        SDL_RenderDrawPoint(r, cx - y, cy + x);

        if (error <= 0.00f) {
            ++y;
            error += ty;
            ty += 2.00f;
        }

        if (error > 0.00f) {
            --x;
            tx += 2.00f;
            error += (tx - diameter);
        }
    }
}

void SDLRenderer::attachWindow(SDL_Window* window) {
    if (r) { SDL_DestroyRenderer(r); r = nullptr; }
    r = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!r) std::cerr << "SDL_CreateRenderer failed: " << SDL_GetError() << '\n';
}

bool SDLRenderer::init(const char* title, int width, int height) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
        return false;
    }

    window = SDL_CreateWindow(title,
                              SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                              width, height, SDL_WINDOW_SHOWN);

    if (!window) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << '\n';
        SDL_Quit();
        return false;
    }

    r = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!r) {
        std::cerr << "SDL_CreateRenderer failed: " << SDL_GetError() << '\n';
        SDL_DestroyWindow(window);
        SDL_Quit();
        return false;
    }

    return true;
}

void SDLRenderer::shutdown() {
    for (auto& [handle, tex] : texturePool) {
        if (tex) SDL_DestroyTexture(tex);
    }
    texturePool.clear();

    if (r)      { SDL_DestroyRenderer(r); r = nullptr; }
    if (window) { SDL_DestroyWindow(window); window = nullptr; }
    SDL_Quit();
}

void SDLRenderer::beginFrame() {
    // (Nothing needed yet; placeholder for future per-frame state)
}

void SDLRenderer::clear(aurora::Color c) {
    if (!r) return;
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_RenderClear(r);
}

void SDLRenderer::endFrame() {
    if (!r) return;
    SDL_RenderPresent(r);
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