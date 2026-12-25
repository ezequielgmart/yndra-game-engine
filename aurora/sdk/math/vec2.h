#pragma once

namespace aurora {

// Minimal 2D vector used by RectTransform. Kept intentionally small:
// only what the layout system needs (no math operators yet).
struct Vec2 {
    float x{0.0f};
    float y{0.0f};
};

}