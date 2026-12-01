#include "SDLRenderer.h"
#include <SDL2/SDL_image.h>   // <-- declara IMG_Load
#include <iostream>

// Key C++ ideas worth internalizing from this snippet:
// auto it = ...find(...) — auto lets the compiler deduce the type; find returns an iterator, not a pointer.
// it->second — for maps, first = key, second = value.
// == .end() — the standard idiom for "element not found" in STL containers.
// (int) — a C-style cast; truncates float → int.
// { ... } brace init — fills struct fields in declaration order.
// & — address-of operator; SDL functions need pointers to rectangles.
// nullptr — the modern C++ "null pointer" literal.


// Loads an image file (PNG via SDL2_image) and registers it in the
// texture pool. Returns a valid handle on success, or 0 on failure.
TextureHandle SDLRenderer::loadTexture(const std::string& path){

    // Guard: we cannot create a GPU texture without a renderer. 
    // If init() was never called (or failed), `r` is still nullptr here. 
    
    if (!r){

        std::cerr << "loadTexture: renderer not initialized\n";
        return 0; // 0 means "invalid handle"

    }
    
    // NEW: return the already-loaded texture for this path
    auto cached = textureByPath.find(path);
    if (cached != textureByPath.end()) return cached->second;

    // Step 1 - Decode the file into an SDL_surface (lives in CPU memory)
    // IMG_LOAD figures out the format from the file bytes, so it handles PNG
    SDL_Surface* surface = IMG_Load(path.c_str());

    if(!surface){ 

        // IMG_GetError() gives the specific reason (file not found, bad PNG...)
        std::cerr << "IMG_Load failed (" << path << "): "
                  << IMG_GetError() << '\n';
        
        return 0; 
    }

    // Step 2 - Upload the surface pixels into a GPU texture. 
    // 'r' is our SDL_Renderer*; it decides how the teture is stored. 
    SDL_Texture* texture = SDL_CreateTextureFromSurface(r, surface);

    // Step 3 - We're done with hte CPU surface; so will set it free. 
    // The texture keeps its own copied pixels, so this is always safe here. 
    // Forgetting this line leaks memory on every load. 
    SDL_FreeSurface(surface); 
    
    // (note: 'surface' is now dangling; do not use it again. )

    if (!texture) {
        std::cerr << "SDL_CreateTextureFromSurface failed: "
                  << SDL_GetError() << '\n';
        return 0;
    }


    // Step 4 - Pick a fresh handle for this texture
    // `Static` inside a function means: the variable is created once and keeps its value between calls. So NextHandle counts 1,2,3...

    // 0 is reserved as invalid, so we start at 1

    static TextureHandle nextHandle = 1; 
    TextureHandle handle = nextHandle++; 


        // Step 5 - Store it so drawSprite(handle, ...) can find it later.
    // texturePool maps handle -> real SDL_Texture*.
    // We also remember path -> handle so a later loadTexture() with the same
    // path returns this handle instead of decoding the image again.
    texturePool[handle] = texture;
    textureByPath[path] = handle;

    // Step 6 - Return the handle to the caller (Game), which never sees SDL.
    return handle;
    
}


// Draws one sprite from an atlas texture onto the screen.
//
// Parameters:
//   tex      - engine handle (an ID, not the real SDL texture).
//   src      - the sub-region of the atlas to copy from (the "sprite frame").
//   dst      - where and how big to draw it on screen, in pixels.
//   rotation - rotation angle for the sprite.
//   tint     - an RGBA color used to multiply the texture's colors.
void SDLRenderer::drawSprite(TextureHandle tex, Rect src, Rect dst,
                             float rotation, Color tint) {

    // The caller gives us an engine handle (a plain uint32_t ID). The actual
    // SDL_Texture* lives in our "texturePool" map. find() searches the map
    // for that key and returns an "iterator" (a kind of pointer to the entry).
    // If the key is not found, find() returns texturePool.end(), which is a
    // special value meaning "past the last element" (i.e. "not found").
    auto it = texturePool.find(tex);

    // Unknown handle -> skip. This protects us from crashing if the caller
    // passes an ID that was never registered via loadTexture(). end() means
    // the lookup failed, so there is no texture to draw; we just return early
    // instead of dereferencing something invalid.
    if (it == texturePool.end()) return;

    // `it` points to a key/value pair. `it->second` is the value of that pair,
    // which in this map is the real SDL_Texture* we want to draw. (`first`
    // would be the key, the uint32_t handle; `second` is the value.)
    SDL_Texture* t = it->second;

    // SDL's own rectangle type (SDL_Rect) uses integers (int), but our engine
    // Rect uses floats (float). We convert each component with C-style casts
    // (int) which truncates the decimals (e.g. 10.9 becomes 10). This is the
    // "source" rectangle: WHICH part of the texture (the atlas region) to read.
    SDL_Rect s{ (int)src.x, (int)src.y, (int)src.w, (int)src.h };

    // Same conversion, but this is the "destination" rectangle: WHERE on the
    // screen to draw it and what SIZE (in pixels). SDL will scale the source
    // region from `s` to fit this `d` rectangle. The { } braces are
    // "brace initialization": they fill the SDL_Rect fields (x, y, w, h) in
    // order, field by field.
    SDL_Rect d{ (int)dst.x, (int)dst.y, (int)dst.w, (int)dst.h };

    // Color modulation: multiplies the RGB channels of the texture by the
    // tint values. With tint = white (255,255,255) nothing changes (default).
    // With, for example, a red tint (255,0,0), the sprite appears red-tinted.
    // NOTE 1: this only affects RGB; alpha (tint.a) is handled separately by
    //         SDL_SetTextureAlphaMod, so transparency in `tint` won't work yet.
    // NOTE 2: this changes the texture state globally, so remember to reset it
    //         or set it on every draw call if different tints are used.
    SDL_SetTextureColorMod(t, tint.r, tint.g, tint.b);

    // SDL_RenderCopyEx is the "draw this texture" call.
    //   r       - our SDL_Renderer* (the drawing context / "pen").
    //   t       - the texture to draw.
    //   &s, &d  - the address of the source and destination rectangles.
    //             SDL wants POINTERS (memory addresses) here, which is why we
    //             use the & symbol ("address-of"), not the values themselves.
    //   rotation- the rotation angle. NOTE: SDL expects DEGREES, but our
    //             engine interface documents radians, so this needs a
    //             conversion (rotation * 180 / PI) or sprites will spin wrong.
    //   nullptr - no rotation center given, so SDL rotates around the center
    //             of the destination rectangle by default.
    //   SDL_FLIP_NONE - do not flip horizontally or vertically.
    SDL_RenderCopyEx(r, t, &s, &d, rotation, nullptr, SDL_FLIP_NONE);


}

// the actual function drawing the rect 
void SDLRenderer::drawColliderRect(float x, 
                                    float y,
                                   float left, 
                                   float top,
                                   float right, 
                                   float bottom,
                                   Color tint) {
    if (!r) return;

    // Build the screen-space rectangle from the collider origin + extents.
    // (right - left) and (bottom - top) are the box width/height.
    SDL_Rect box{
        (int)(x + left),
        (int)(y + top),
        (int)(right - left),
        (int)(bottom - top)
    };

    // Apply the tint (red by default) as the draw color, then draw only the
    // outline of the rectangle so the sprite stays visible underneath.
    SDL_SetRenderDrawColor(r, tint.r, tint.g, tint.b, tint.a);
    SDL_RenderDrawRect(r, &box);
}


// the actual function drawing the rect
// -- NOTE SDL does not draw a circle native, so we need to do it using an algorimth
void SDLRenderer::drawColliderCircle(float cx, 
                                    float cy,
                                   float radius, 
                                   Color tint) {
    if (!r) return;

    const float diameter = (radius * 2);                            
    
    
    float x = (radius - 1.00f);
    float y = 0.00f;
    float tx = 1.00f;
    float ty = 1.00f;
    float error = (tx - diameter);

    while (x >= y) {
        // draws the 8 octnes at the same time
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
    
    // Destroy every texture in the pool.
    for (auto& [handle, tex] : texturePool) {
        if (tex) SDL_DestroyTexture(tex);
    }
    texturePool.clear();

    if (r)      { SDL_DestroyRenderer(r); r = nullptr; }
    if (window) { SDL_DestroyWindow(window); window = nullptr; }
    SDL_Quit();
}

// starts a new frame. For SDL, this just resets the renderer target. 
void SDLRenderer::beginFrame(){

    // (Nothing needed yet; placeholder for future per-frame state)
}

// Fills the whole screen with a single color. This is needed to refresh the "canvas"  
void SDLRenderer::clear(Color c) { 

    if (!r) return; 

    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a); 
    SDL_RenderClear(r); 

}

// Ends the frame by presenting what we drew to the screen 
void SDLRenderer::endFrame(){
    if (!r) return; 
    SDL_RenderPresent(r); 

}

// Single per-frame event pump. This is the ONLY place that drains SDL's event
// queue, which guarantees keyboard state is read exactly once and never lost.
bool SDLRenderer::pumpEvents(aurora::IInput& input) {
    SDL_Event event;
    bool keepRunning = true;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            keepRunning = false;             // window closed -> stop the loop
        } else {
            // Forward everything else; the input backend filters KEYDOWN/KEYUP
            // and updates its key-state array. No other code drains the queue.
            input.handleSDLEvent(event);
        }
    }
    return keepRunning;
}
