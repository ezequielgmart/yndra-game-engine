// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "json_handler.h"

#include <fstream>
#include <string>

namespace aurora {

nlohmann::json JsonFileLoader::load(const std::string& path) {
    std::ifstream file(path);

    // 1) Verificar que el archivo se abrió
    if (!file.is_open()) {
        throw JsonFileException(path, "could not open file");
    }

    // 2) Parsear el contenido del stream al JSON
    nlohmann::json data;
    try {
        file >> data;
    } catch (const nlohmann::json::parse_error& e) {
        throw JsonFileException(
            path,
            std::string("parse error at byte ") + std::to_string(e.byte) +
            ": " + e.what()
        );
    }

    // 3) Validar que el top-level sea un objeto o array
    if (!data.is_object() && !data.is_array()) {
        throw JsonFileException(path,
                                "top-level JSON value must be an object or array");
    }

    return data;
}

} // namespace aurora