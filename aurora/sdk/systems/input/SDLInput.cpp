// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "SDLInput.h"
#include <algorithm>   

namespace aurora {


    // Map an SDL physical key position to an engine key.
    // Using scancodes (not keycodes) keeps controls layout-independent.
    //
    // NOTE: SDL_Scancode has ~230 enumerators and the engine only maps ~80 of
    // them; the rest intentionally fall to `default: Key::Unknown`. That is
    // expected, so we silence GCC's -Wswitch for THIS function only (otherwise
    // the build prints 200+ "enumeration value ... not handled" lines).

    #if defined(__GNUC__)
    #  pragma GCC diagnostic push
    #  pragma GCC diagnostic ignored "-Wswitch"
    #endif
    
    Key SDLInput::toEngineKey(SDL_Scancode scancode) {
        switch (scancode) {

        // ─── ARROWS ─────────────────────────────────────────────
        case SDL_SCANCODE_LEFT:  return Key::Left;
        case SDL_SCANCODE_RIGHT: return Key::Right;
        case SDL_SCANCODE_UP:    return Key::Up;
        case SDL_SCANCODE_DOWN:  return Key::Down;

        // ─── LETTERS ──────────────────────────────────────────────
        case SDL_SCANCODE_A: return Key::A;
        case SDL_SCANCODE_B: return Key::B;
        case SDL_SCANCODE_C: return Key::C;
        case SDL_SCANCODE_D: return Key::D;
        case SDL_SCANCODE_E: return Key::E;
        case SDL_SCANCODE_F: return Key::F;
        case SDL_SCANCODE_G: return Key::G;
        case SDL_SCANCODE_H: return Key::H;
        case SDL_SCANCODE_I: return Key::I;
        case SDL_SCANCODE_J: return Key::J;
        case SDL_SCANCODE_K: return Key::K;
        case SDL_SCANCODE_L: return Key::L;
        case SDL_SCANCODE_M: return Key::M;
        case SDL_SCANCODE_N: return Key::N;
        case SDL_SCANCODE_O: return Key::O;
        case SDL_SCANCODE_P: return Key::P;
        case SDL_SCANCODE_Q: return Key::Q;
        case SDL_SCANCODE_R: return Key::R;
        case SDL_SCANCODE_S: return Key::S;
        case SDL_SCANCODE_T: return Key::T;
        case SDL_SCANCODE_U: return Key::U;
        case SDL_SCANCODE_V: return Key::V;
        case SDL_SCANCODE_W: return Key::W;
        case SDL_SCANCODE_X: return Key::X;
        case SDL_SCANCODE_Y: return Key::Y;
        case SDL_SCANCODE_Z: return Key::Z;

        // ─── Numbers (Top row) ─────────────────────────────
        case SDL_SCANCODE_0: return Key::Num0;
        case SDL_SCANCODE_1: return Key::Num1;
        case SDL_SCANCODE_2: return Key::Num2;
        case SDL_SCANCODE_3: return Key::Num3;
        case SDL_SCANCODE_4: return Key::Num4;
        case SDL_SCANCODE_5: return Key::Num5;
        case SDL_SCANCODE_6: return Key::Num6;
        case SDL_SCANCODE_7: return Key::Num7;
        case SDL_SCANCODE_8: return Key::Num8;
        case SDL_SCANCODE_9: return Key::Num9;

        // ─── FN  ─────────────────────────────────────────────
        case SDL_SCANCODE_F1:  return Key::F1;
        case SDL_SCANCODE_F2:  return Key::F2;
        case SDL_SCANCODE_F3:  return Key::F3;
        case SDL_SCANCODE_F4:  return Key::F4;
        case SDL_SCANCODE_F5:  return Key::F5;
        case SDL_SCANCODE_F6:  return Key::F6;
        case SDL_SCANCODE_F7:  return Key::F7;
        case SDL_SCANCODE_F8:  return Key::F8;
        case SDL_SCANCODE_F9:  return Key::F9;
        case SDL_SCANCODE_F10: return Key::F10;
        case SDL_SCANCODE_F11: return Key::F11;
        case SDL_SCANCODE_F12: return Key::F12;
        case SDL_SCANCODE_F13: return Key::F13;
        case SDL_SCANCODE_F14: return Key::F14;
        case SDL_SCANCODE_F15: return Key::F15;
        case SDL_SCANCODE_F16: return Key::F16;
        case SDL_SCANCODE_F17: return Key::F17;
        case SDL_SCANCODE_F18: return Key::F18;
        case SDL_SCANCODE_F19: return Key::F19;
        case SDL_SCANCODE_F20: return Key::F20;
        case SDL_SCANCODE_F21: return Key::F21;
        case SDL_SCANCODE_F22: return Key::F22;
        case SDL_SCANCODE_F23: return Key::F23;
        case SDL_SCANCODE_F24: return Key::F24;

        // ─── System/Control  ───────────────────────────────────
        case SDL_SCANCODE_ESCAPE:     return Key::Escape;
        case SDL_SCANCODE_TAB:        return Key::Tab;
        case SDL_SCANCODE_CAPSLOCK:   return Key::CapsLock;
        case SDL_SCANCODE_BACKSPACE:  return Key::Backspace;
        case SDL_SCANCODE_RETURN:     return Key::Enter;
        case SDL_SCANCODE_KP_ENTER:   return Key::NumpadEnter;
        case SDL_SCANCODE_SPACE:      return Key::Space;

        // ─── No mapped yet ─────────
        default: return Key::Unknown;
    }
    }

    #if defined(__GNUC__)
    #  pragma GCC diagnostic pop
    #endif

    // O(1): direct array read. Guard Unknown (index 0) so an untracked key
    // can never report "down".
    bool SDLInput::isKeyDown(Key key) const {
        if (key == Key::Unknown) return false;
        return keys_[static_cast<size_t>(key)];
    }

    void SDLInput::onKeyDown(Key key) {
        if (key == Key::Unknown) return;
        keys_[static_cast<size_t>(key)] = true;
    }

    void SDLInput::onKeyUp(Key key) {
        if (key == Key::Unknown) return;
        keys_[static_cast<size_t>(key)] = false;
    }

    // Releases every key. Keys live in a raw C array (bool keys_[kKeyCount]),
    // so we std::fill it (not .fill()). Resets the whole state to "up".
    void SDLInput::clearAllKeys() {
        std::fill(keys_, keys_ + kKeyCount, false);
    }

    // Route a raw SDL event here. The event pump (SDLRenderer) calls this for
    // every KEYDOWN/KEYUP so all key-state bookkeeping stays inside this backend.
    void SDLInput::handleSDLEvent(const SDL_Event& event) {
        if (event.type == SDL_KEYDOWN) {
            // Ignore OS auto-repeat so a held key doesn't re-trigger "pressed".
            if (event.key.repeat) return;
            onKeyDown(toEngineKey(event.key.keysym.scancode));
        } else if (event.type == SDL_KEYUP) {
            onKeyUp(toEngineKey(event.key.keysym.scancode));
        } else if (event.type == SDL_WINDOWEVENT) {
            // When the window loses focus, SDL may swallow the KEYUP of keys
            // that were held at that moment (typical after Alt+Tab). Without
            // clearing, such a key stays "down" forever and would fire a false
            // edge later ("P pressed" with no key touched).
            if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                clearAllKeys();
            }
        }
    }

} // namespace aurora