// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "time.h"

namespace aurora {

void Time::beginFrame(float dt, bool paused) {
    // Pausing zeroes dt instead of skipping the update call: components keep a
    // simple contract (onUpdate always runs with a valid dt) and movement stops
    // naturally because speed * 0 == 0. elapsed() must NOT grow while paused.
    delta_ = paused ? 0.0f : dt;
    if (!paused) {
        elapsed_ += delta_;
    }
}

} // namespace aurora