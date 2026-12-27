// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once
#include "IInput.h"
#include <SDL2/SDL.h>
#include <cstddef>

namespace aurora {

    class SDLInput final : public IInput {
    private:
        // One bool per engine key. Indexed by the underlying int of Key.
        // NOTE: there is no `_Count` sentinel in the Key enum, so we size the
        // array from the LAST enumerator (Key::Space) + 1. Keep this in sync if
        // you ever add a key after Space in key.h.
        static constexpr size_t kKeyCount = static_cast<size_t>(Key::Space) + 1;
        bool keys_[kKeyCount] = { false };

        static Key toEngineKey(SDL_Scancode scancode);

    public:
        SDLInput() = default;
        ~SDLInput() override = default;

        bool isKeyDown(Key key) const override;
        void onKeyDown(Key key) override;
        void onKeyUp(Key key) override;

        void handleSDLEvent(const SDL_Event& event);

        // Releases every key. Called when the window loses focus: a KEYUP may
        // have been swallowed while unfocused (Alt+Tab etc.), which would leave
        // a key stuck "down" forever.
        void clearAllKeys();
    };

} // namespace aurora