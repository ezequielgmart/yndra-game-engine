#pragma once
#include "IRenderer.h"
#include <SDL2/SDL.h>
#include <cstddef>
#include <unordered_map>
#include <vector>

class SDLRenderer final : public aurora::IRenderer {
public:
    // IRenderer contract -----------------------------------------------------
    bool init(const char* title, int width, int height) override;
    void shutdown() override;

    bool pumpEvents(aurora::IInput& input) override;

    aurora::TextureHandle createTextureFromMemory(const void* data,
                                                  std::size_t size) override;
    void destroyTexture(aurora::TextureHandle tex) override;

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
};