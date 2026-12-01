#pragma once
#include "IRenderer.h"
#include <SDL2/SDL.h>
#include <string>
#include <unordered_map>

class SDLRenderer final : public IRenderer {
    SDL_Renderer* r = nullptr;
    SDL_Window* window = nullptr;   

    // Maps engine handles to real SDL textures.
    std::unordered_map<TextureHandle, SDL_Texture*> texturePool;

    // Cache of already-loaded textures keyed by file path, so the same
    // image is decoded and uploaded only once (e.g. 21 bricks sharing a sprite).
    std::unordered_map<std::string, TextureHandle> textureByPath;

public:

    bool init(const char* title, int width, int height) override; 
    void shutdown() override; 
    
    bool pumpEvents(aurora::IInput& input) override;   // <-- was: bool pollEvents() override;
    

    // Register a texture and get a handle back.
    TextureHandle loadTexture(const std::string& path) override;

    void attachWindow(SDL_Window* window); // creates the internal SDL_Renderer
    void drawSprite(TextureHandle tex, Rect src, Rect dst,
                    float rotation, Color tint) override;


    void drawColliderRect(float x, 
                            float y, 
                            float left, 
                            float top, 
                            float right, 
                            float bottom, 
                            Color tint) override;  

    void drawColliderCircle(float cx, 
                            float cy, 
                            float radius, 
                            Color tint) override;                

    void beginFrame() override; 
    void clear(Color c) override; 
    void endFrame() override; 

    

};