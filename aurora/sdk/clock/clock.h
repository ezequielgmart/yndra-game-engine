// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.


#pragma once
#include <cstdint>

namespace aurora {

// Monotonic, high-resolution time source. Deliberately NOT an interface:
// unlike the renderer/input, the time source does not change per backend.
// steady_clock is monotonic (never jumps backwards on clock adjustments),
// which is exactly what a per-frame delta needs.
class Clock {
public:
    Clock();

    // Seconds elapsed since the previous call. First call returns 0.
    float tick();

private:
    // Stored as raw steady_clock ticks to avoid float drift across frames.
    std::int64_t lastTicks_;
    double ticksPerSecond_; // cached once in the ctor
};

} // namespace aurora