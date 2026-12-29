// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "path_utils.h"

#ifdef _WIN32
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>
#endif

namespace aurora {

    std::string executableDir() {
#ifdef _WIN32
        // GetModuleFileNameA needs a buffer; grow until it fits.
        // MAX_PATH is 260, but long-path installs can exceed it, so we try a
        // larger fixed buffer first and fall back gracefully.
        char buffer[MAX_PATH * 4];
        const DWORD len = GetModuleFileNameA(nullptr, buffer, sizeof(buffer));
        if (len == 0 || len == sizeof(buffer)) {
            return {};   // failed, or truncated (path longer than buffer)
        }

        std::string fullPath(buffer, len);

        // Drop the "\aurora.exe" (or "/aurora.exe") part to keep the folder.
        const std::size_t slash = fullPath.find_last_of("\\/");
        if (slash == std::string::npos) return {};   // no separator => no dir
        return fullPath.substr(0, slash);
#else
        // Non-Windows not implemented yet (engine targets Windows/MinGW).
        return {};
#endif
    }

} // namespace aurora