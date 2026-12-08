#pragma once
#include "IRenderer.h"
#include <SDL2/SDL.h>
#include <string>
#include <unordered_map>

class SDLRenderer final : public aurora::IRenderer {
    SDL_Renderer* r = nullptr;
    SDL_Window* window = nullptr;

    // Maps engine handles to real SDL textures.
    std::unordered_map<aurora::TextureHandle, SDL_Texture*> texturePool;

    // Cache of already-loaded textures keyed by file path, so the same
    // image is decoded and uploaded only once (e.g. 21 bricks sharing a sprite).
    std::unordered_map<std::string, aurora::TextureHandle> textureByPath;

public:
    bool init(const char* title, int width, int height) override;
    void shutdown() override;

    bool pumpEvents(aurora::IInput& input) override;

    // Register a texture and get a handle back.
    aurora::TextureHandle loadTexture(const std::string& path) override;

    void attachWindow(SDL_Window* window); // creates the internal SDL_Renderer

    void drawSprite(aurora::TextureHandle tex,
                    aurora::Rect src,
                    aurora::Rect dst,
                    float rotation,
                    aurora::Color tint) override;

    void drawColliderRect(float x,
                          float y,
                          float left,
                          float top,
                          float right,
                          float bottom,
                          aurora::Color tint) override;

    void drawColliderCircle(float cx,
                            float cy,
                            float radius,
                            aurora::Color tint) override;

    void beginFrame() override;
    void clear(aurora::Color c) override;
    void endFrame() override;
};