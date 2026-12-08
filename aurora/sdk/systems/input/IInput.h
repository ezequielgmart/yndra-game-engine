#pragma once
#include "key.h"


// Forward declaration of SDL's event union. We only need the NAME here to
// accept a reference; the full definition is only required in .cpp files that
// actually touch the event (SDLInput.cpp). This keeps IInput free of SDL headers.
union SDL_Event;

// Abstract input interface. Mirrors the IRenderer philosophy: the engine only
// depends on this contract, never on SDL. A different backend (e.g. GLFW)
// could implement it without touching game code.

namespace aurora { 

    class IInput {

        public: 

        // Virtual destructor: safe deletion through an IInput pointer.
        virtual ~IInput() = default; 

        // ---- State query (called by game logic every frame) ----

        // Returns true while the given key is physically held down.
        // O(1): a single array read in the concrete implementation.
        virtual bool isKeyDown(Key key) const = 0;
        
        // ---- Event intake (called by the single event pump per frame) ----

        // Notify that a key began being held. The concrete input updates the
        // "pressed" state for that key.
        virtual void onKeyDown(Key key) = 0;
        
        // Notify that a key was released. The concrete input clears the state.
        virtual void onKeyUp(Key key) = 0;

        // Process one raw backend event (e.g. SDL) and update key state.
        // Takes a reference to the forward-declared union; only implementations
        // that include <SDL2/SDL.h> see its fields.
        virtual void handleSDLEvent(const SDL_Event& event) = 0;
    };

// *** namespace aurora ***
}