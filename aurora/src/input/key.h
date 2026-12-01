#pragma once


// Engine-owned key identifiers.
//
// Why not use SDL_Scancode directly everywhere? Because the engine must stay
// backend-agnostic: game code (Player, etc.) should never include SDL headers.
// Only the concrete backend (SDLInput) knows how to translate a real SDL key
// into one of these values.
//
// Extend this enum as new keys are needed (Space, Escape, arrows, etc.).


namespace aurora { 

    enum class Key { 
        Unknown = 0,
        Left,
        Right,
        Up,
        Down,
        // (TODO) Space, Escape, Enter, ...

    };
}