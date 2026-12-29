// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once
#include "key.h"

union SDL_Event;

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