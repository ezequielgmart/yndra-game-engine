// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once

#include <stdexcept>
#include <string>

#include <nlohmann/json.hpp>

namespace aurora {

// Excepción específica para errores de carga de JSON.
// Hereda de std::runtime_error para que los catch genéricos
// (catch (const std::exception&)) la atrapen también.
class JsonFileException : public std::runtime_error {
public:
    JsonFileException(const std::string& path, const std::string& detail)
        : std::runtime_error("JSON file '" + path + "': " + detail),
          path_(path),
          detail_(detail) {}

    // Accesores útiles para logging estructurado
    const std::string& path()   const noexcept { return path_; }
    const std::string& detail() const noexcept { return detail_; }

private:
    std::string path_;
    std::string detail_;
};

class JsonFileLoader {
public:
    // Reads and parses `path`. Throws JsonFileException if the file cannot be
    // opened, if the JSON is malformed, or if the top-level value is not a
    // JSON object/array (a "document"); a bare number/string is rejected.
    static nlohmann::json load(const std::string& path);
};

} // namespace aurora