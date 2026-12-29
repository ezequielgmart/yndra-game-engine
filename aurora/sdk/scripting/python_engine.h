// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#pragma once

#include <string>
#include <vector>

namespace aurora {

class PythonEngine {
public:
    static PythonEngine& instance();

    // Starts the interpreter and appends <scriptsDir> PLUS every discovered
    // sub-folder (scriptFolders) to sys.path. The folders come from the
    // engine's recursive scan, so a new sub-folder needs no code change.
    bool init(const std::string& scriptsDir,
              const std::vector<std::string>& scriptFolders);

    void shutdown();

    bool isInitialized() const { return initialized_; }

    PythonEngine(const PythonEngine&) = delete;
    PythonEngine& operator=(const PythonEngine&) = delete;

private:
    PythonEngine() = default;
    ~PythonEngine();

    bool initialized_{false};
};

} // namespace aurora