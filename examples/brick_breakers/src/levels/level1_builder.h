#pragma once

// Forward declaration only: we take a reference, no need for the full Scene here.
// Keeps this header light and avoids pulling scene.h into every includer.
namespace aurora { class Scene; }

namespace brick_breakers {

    // Builds level 1 into the given scene: ball, paddle, walls, bricks, managers.
    // Single source of truth used both at startup (main.cpp) AND on level restart,
    // so a restart can never drift from the initial layout.
    void buildLevel1(aurora::Scene& scene);

}