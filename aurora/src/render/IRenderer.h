// the game engine only knows this interface 

#pragma once
#include <cstdint>
#include <string>

#include "input/IInput.h"   // <-- ADD: pumpEvents needs the IInput contract


    // RGBA color (each channel is 8-bit, so 0-255 per color).
struct Color { uint8_t r, g, b, a; };

// Axis-aligned rectangle. When used as `src` it describes a region of a
// texture atlas; when used as `dst` it describes a position and size (in
// pixels) on the screen.
struct Rect { float x, y, w, h; };

// Engine-owned texture identifier. Deliberately NOT an SDL_Texture so the
// rendering interface stays backend-agnostic; the concrete renderer maps
// this handle to a real GPU/backend resource internally.
using TextureHandle = uint32_t;

// Abstract rendering interface. Concrete backends (SDL, OpenGL, etc.)
// implement it so the rest of the engine never depends on a specific API.
class IRenderer {
public:
    // Virtual destructor: safe deletion through an IRenderer pointer.
    virtual ~IRenderer() = default;

    // Create backend resources (window, GPU context...). Returns false on failure.
    virtual bool init(const char* title, int width, int height) = 0;

    // Release backend resources.
    virtual void shutdown() = 0;

    
    // Loads an image from disk and returns a handle (0 on failure).
    virtual TextureHandle loadTexture(const std::string& path) = 0;   // <-- ADD

    // Called once at the start of a frame; sets up any per-frame state.
    virtual void beginFrame() = 0;

    // Fills the whole back buffer with a single color.
    virtual void clear(Color c) = 0;

    // Draws a sprite from an atlas.
    //   tex      - handle to the texture containing the sprite.
    //   src      - sub-region of the atlas to sample from.
    //   dst      - destination position and size on the screen.
    //   rotation - rotation in radians around the sprite's origin (default 0).
    //   tint     - per-draw color modulation (default = opaque white, i.e. no tint).
    virtual void drawSprite(TextureHandle tex,
                            Rect src,  // atlas' region
                            Rect dst,  // position+size on the screen
                            float rotation = 0.f,
                            Color tint = {255, 255, 255, 255}) = 0;

                            // draws the red rectangle in debug mode -- TODO IF debug mode

    virtual void drawColliderRect(float x, 
                                    float y, 
                                    float left, 
                                    float top, 
                                    float right, 
                                    float bottom, 
                                    Color tint = {255, 0, 0, 255}) = 0;     
    
                                    // draws the red circle in debug mode -- TODO if debug mode 
    virtual void drawColliderCircle(float cx, 
                                    float cy, 
                                    float radius, 
                                    Color tint = {255, 0, 0, 255}) = 0;                 

                                    

    // Called once at the end of a frame; flushes/presents the back buffer.
    virtual void endFrame() = 0;

    // Non-blocking event pump; runs ONCE per frame. Returns false when the
    // user wants to quit. Keyboard events are forwarded to `input` so the
    // engine keeps a single SDL_PollEvent loop while input state stays synced.
    // (IInput lives in namespace aurora; IRenderer is global, hence the prefix.)
    virtual bool pumpEvents(aurora::IInput& input) = 0;
};

