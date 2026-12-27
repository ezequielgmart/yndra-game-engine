
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.


#include "clock.h"
#include <chrono>

namespace aurora {

namespace {
    using SteadyClock = std::chrono::steady_clock;

    // steady_clock::duration can have any period; convert precisely via `period`.
    // Computed once: it is constant for the whole process lifetime.
    double ticksPerSecond() {
        return static_cast<double>(SteadyClock::period::den) /
               static_cast<double>(SteadyClock::period::num);
    }

    std::int64_t nowTicks() {
        return SteadyClock::now().time_since_epoch().count();
    }
}

Clock::Clock()
    : lastTicks_(nowTicks()), ticksPerSecond_(ticksPerSecond()) {}

float Clock::tick() {
    const std::int64_t now = nowTicks();
    // Compute the delta in double to reduce drift, then downcast to float once.
    const double seconds = static_cast<double>(now - lastTicks_) / ticksPerSecond_;
    lastTicks_ = now;
    return static_cast<float>(seconds);
}

} // namespace aurora