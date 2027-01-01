// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once

#include <string>
#include "systems/render/render_types.h"   // Color (needed to hold it by value)

namespace aurora {

// ---------------------------------------------------------------------------
// BootstrapOptions
// Fields vary per game; leave them empty/zero to fall back to project.json
// and engine defaults. An empty struct is a valid call.
//
// TODO: backend injection (rendererOverride/audioOverride/inputOverride)
// not modeled yet. SDL2 is the only backend today; adding the overrides now
// would be speculative. Add them when a second backend or headless mode exists.
// ---------------------------------------------------------------------------
struct BootstrapOptions {
    std::string configRoot;               // root containing project.json
    std::string title;                    // empty -> project.json's project_name
    int  width  = 0;                      // 0 -> project.json / engine default
    int  height = 0;
    Color clearColor{0, 0, 0, 255};       // opaque black, matches old literal
    std::string bootSceneKey;             // empty -> project.json's game_scene_boot
};

// Single engine entrypoint: backends + config + loop + teardown.
// Returns 0 on success, non-zero on failure.
int BootstrapRun(const BootstrapOptions& opts);

} // namespace aurora