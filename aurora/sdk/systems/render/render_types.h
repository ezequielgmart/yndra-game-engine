// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#pragma once
#include <cstdint>
#include <string>

namespace aurora {

    // RGBA color (each channel is 8-bit, so 0-255 per color).
    struct Color { uint8_t r, g, b, a; };

    // Axis-aligned rectangle (atlas region or screen position+size, in pixels).
    struct Rect { float x, y, w, h; };

    // Engine-owned texture identifier, backend-agnostic.
    using TextureHandle = uint32_t;

    using FontHandle = uint32_t;

    
    // Stable logical name used to reference a texture across dev and release
    // e.g. "brick_red", "paddle", "sprites/ball" — NOT a filesystem path.
    // The same exact string is the key inside the packed .data file.
    using TextureKey = std::string;

} // namespace aurora