// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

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

        // --- ARROWS ----------------------------------

        Left,
        Right,
        Up,
        Down,

        // ─── LETTERS ──────────────────────────────────────────────
        A, B, C, D, E, F, G, H, I, J, K, L, M,
        N, O, P, Q, R, S, T, U, V, W, X, Y, Z,

        // ─── Numbers (Top row) ─────────────────────────────
        Num0, Num1, Num2, Num3, Num4,
        Num5, Num6, Num7, Num8, Num9,

        // ─── FN ───────────────────────────────────
        F1,  F2,  F3,  F4,  F5,  F6,
        F7,  F8,  F9,  F10, F11, F12,
        F13, F14, F15, F16, F17, F18,
        F19, F20, F21, F22, F23, F24,

        // ─── System / Control ───────────────────────────────────
        Escape,
        Tab,
        CapsLock,
        Backspace,
        Enter,
        NumpadEnter,
        Space,

    };
}