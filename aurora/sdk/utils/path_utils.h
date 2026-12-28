// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once

#include <string>

namespace aurora {

    // Returns the directory that contains the running executable
    // (e.g. "C:/Games/MyGame" for "C:/Games/MyGame/aurora.exe").
    //
   
    // Uses the Win32 API directly (no <filesystem>) because MinGW's libstdc++
    // fails to link std::filesystem's UTF-8/UTF-16 codecvt helpers
    // (same quirk documented in resource_manager.cpp).
    //
    // Always returns a path WITHOUT a trailing slash. Returns "" on failure.
    std::string executableDir();

} // namespace aurora