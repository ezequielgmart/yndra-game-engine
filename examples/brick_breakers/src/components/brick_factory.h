#pragma once

namespace aurora { class GameObject; class Scene; }   // forward declaration: only a pointer is used here

namespace brickBreakers {

    // Intrinsic brick size. inline constexpr so LevelManager can also read them
    // for layout math without ODR issues (C++17+).
    inline constexpr float kBrickWidth  = 66.0f;
    inline constexpr float kBrickHeight = 30.0f;

    // Builds ONE brick at (x, y). Returns the Scene-owned object, or nullptr.
    aurora::GameObject* createBrick(aurora::Scene* scene, float x, float y);

}