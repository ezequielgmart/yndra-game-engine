// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once

namespace aurora {

// Per-frame time state consumed by gameplay (components query dt / elapsed /
// pause). This is the abstraction worth having: consumers depend on this, not
// on the clock source, so tests can inject a controlled dt and the game can
// pause without touching every behavior.
class Time {
public:
    // Starts a new frame. dt = seconds since the last frame (already clamped).
    // When paused, dt is forced to 0 so gameplay freezes but rendering continues.
    void beginFrame(float dt, bool paused);

    float delta()   const { return delta_; }    // this frame's dt (0 when paused)
    float elapsed() const { return elapsed_; }  // summed dt since start (excludes paused frames)

private:
    float delta_   = 0.0f;
    float elapsed_ = 0.0f;
};

} // namespace aurora