#pragma once
#include "IInput.h"
#include <SDL2/SDL.h>

// Concrete IInput backend built on SDL.
//
// This is the ONLY place (besides SDLRenderer) that includes SDL for input.
// It keeps a plain state array indexed by the engine's Key enum, so the game
// code can query it in O(1) without ever seeing an SDL type.
namespace aurora {

    class SDLInput final : public IInput {
    private:
        // One bool per engine key. Indexed by the underlying int of Key.
        // Sized from the enum's _Count sentinel so it always covers every key.
        static constexpr size_t kKeyCount = static_cast<size_t>(Key::Down) + 1;
        bool keys_[kKeyCount] = { false };

        // Translate an SDL scancode (physical key) into an engine Key.
        // Returns Key::Unknown for keys the engine does not care about.
        static Key toEngineKey(SDL_Scancode scancode);

    public:
        SDLInput() = default;
        ~SDLInput() override = default;

        // ---- IInput interface ----

        // O(1) state read used by game logic each frame.
        bool isKeyDown(Key key) const override;

        // Update the stored state when a key goes down / up.
        void onKeyDown(Key key) override;
        void onKeyUp(Key key) override;

        // ---- SDL helper ----

        // Convenience overload: extract the scancode from a raw SDL event and
        // route it to onKeyDown/onKeyUp. Called by the single event pump in
        // SDLRenderer so the translation lives here, not in the loop.
        void handleSDLEvent(const SDL_Event& event);
    };

} // namespace aurora