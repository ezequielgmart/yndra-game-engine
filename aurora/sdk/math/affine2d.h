// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once

#include <cmath>

namespace aurora {

/*
  Affine2D
  --------
  A 2D affine transform stored as a 2x3 matrix:

      | a  b  tx |
      | c  d  ty |
      | 0  0  1  |

  It represents: scale, rotation and translation (in any combination).
  Composition is associative:    (A * B) applies B first, then A.

  Why this exists:
    Aurora's Transform needs to compose a parent's transform with a child's
    local transform to obtain the child's WORLD transform:
        world(child) = world(parent) * local(child)
  Keeping the math in ONE small value type (instead of repeating formulas)
  avoids bugs with rotation/scale order and gives RectTransform (step 2) a
  ready-made building block.

  Everything here is header-only and inline: zero binary symbols added.
*/
struct Affine2D {
    float a{1.0f};   // | a b tx |
    float b{0.0f};   // | c d ty |
    float c{0.0f};   // | 0 0  1 |
    float d{1.0f};
    float tx{0.0f};
    float ty{0.0f};

    // ---- Factory: build a transform from position/rotation/scale ---------
    // Convention (same as Unity 2D, degrees, counter-clockwise):
    //   scale -> rotate -> translate.  y grows UP (screen-up) to match
    //   Aurora's existing Transform (physics/rendering treat Y as vertical).
    static Affine2D fromTRS(float x, float y, float rotationDeg, float scale) {
        const float r = rotationDeg * 3.14159265358979323846f / 180.0f;
        const float cs = std::cos(r);
        const float sn = std::sin(r);
        const float s  = scale;

        Affine2D m;
        m.a  = cs * s;
        m.b  = -sn * s;
        m.c  = sn * s;
        m.d  = cs * s;
        m.tx = x;
        m.ty = y;
        return m;
    }

    // ---- Compose: this * rhs  (rhs is applied first, then this) ----------
    Affine2D operator*(const Affine2D& rhs) const {
        Affine2D out;
        // Rotation/scale block (2x2)
        out.a  = a * rhs.a + b * rhs.c;
        out.b  = a * rhs.b + b * rhs.d;
        out.c  = c * rhs.a + d * rhs.c;
        out.d  = c * rhs.b + d * rhs.d;
        // Translation
        out.tx = a * rhs.tx + b * rhs.ty + tx;
        out.ty = c * rhs.tx + d * rhs.ty + ty;
        return out;
    }

    // ---- Apply to a point ------------------------------------------------
    // Returns the transformed (x, y). Used to turn a LOCAL position into
    // WORLD by applying the parent's world matrix.
    void apply(float px, float py, float& outX, float& outY) const {
        outX = a * px + b * py + tx;
        outY = c * px + d * py + ty;
    }
};

} // namespace aurora