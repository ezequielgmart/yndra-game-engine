// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#pragma once

namespace aurora {

// Minimal 2D vector used by RectTransform. Kept intentionally small:
// only what the layout system needs (no math operators yet).
struct Vec2 {
    float x{0.0f};
    float y{0.0f};
};

}