#include "SDLInput.h"

namespace aurora {

    // Map an SDL physical key position to an engine key.
    // Using scancodes (not keycodes) keeps controls layout-independent:
    // "the key on the left" means the same thing on any keyboard language.
    Key SDLInput::toEngineKey(SDL_Scancode scancode) {
        switch (scancode) {
            case SDL_SCANCODE_LEFT:  return Key::Left;
            case SDL_SCANCODE_RIGHT: return Key::Right;
            case SDL_SCANCODE_UP:    return Key::Up;
            case SDL_SCANCODE_DOWN:  return Key::Down;
            default:                 return Key::Unknown; // not tracked
        }
    }

    // O(1): direct array read. Guard Unknown (index 0) so an untracked key
    // can never report "down".
    bool SDLInput::isKeyDown(Key key) const {
        if (key == Key::Unknown) return false;
        return keys_[static_cast<size_t>(key)];
    }

    // Mark a key as held.
    void SDLInput::onKeyDown(Key key) {
        if (key == Key::Unknown) return;
        keys_[static_cast<size_t>(key)] = true;
    }

    // Clear the held state for a released key.
    void SDLInput::onKeyUp(Key key) {
        if (key == Key::Unknown) return;
        keys_[static_cast<size_t>(key)] = false;
    }

    // Route a raw SDL event here. The event pump (SDLRenderer) calls this for
    // every KEYDOWN/KEYUP so all key-state bookkeeping stays inside this backend.
    void SDLInput::handleSDLEvent(const SDL_Event& event) {
        if (event.type == SDL_KEYDOWN) {
            // Ignore OS auto-repeat so a held key doesn't re-trigger "pressed"
            // logic (state stays true anyway, but this keeps semantics clean).
            if (event.key.repeat) return;
            onKeyDown(toEngineKey(event.key.keysym.scancode));
        } else if (event.type == SDL_KEYUP) {
            onKeyUp(toEngineKey(event.key.keysym.scancode));
        }
    }

} // namespace aurora