#include "resource_manager.h"
#include "systems/render/IRenderer.h"
#include "world/world.h"
#include "world/event_registry.h" 
#include <nlohmann/json.hpp>
#include <cstdio>
#include <vector>
#include <string>

/*
directory enumeration WITHOUT std::filesystem. MinGW's
 libstdc++ fails to link std::filesystem::path's UTF-8/UTF-16 codecvt helpers
 (undefined reference to std::__codecvt_utf8_utf16_base<wchar_t>::...), the
 same MinGW quirk already documented in python_engine.cpp. We use the Win32
 directory API directly, which avoids pulling that template in.

*/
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

    ResourcesManager::ResourcesManager(IRenderer& renderer)
        : renderer_(renderer) {}

    TextureHandle ResourcesManager::loadTexture(const std::string& key) {

        // 1. Cache hit: same logical key -> same handle, no re-decode.
        auto it = textureCache_.find(key);
        if (it != textureCache_.end()) return it->second;


        // 2. Resolve the raw bytes according to the current mode.
        //    Both branches return the SAME type (std::vector<uint8_t>) so the
        //    decode/upload step below is fully shared.
        std::vector<uint8_t> bytes;

        if (World::instance().getDevMode()) {
            // DEV: logical key -> disk path by convention.
            bytes = readFileToBuffer(devPathFor(key));
        } else {
            // RELEASE: the SAME key is the pack index key.
            // bytes = pack_.extract(key);
        }

        if (bytes.empty()) {
            // Loud failure: helps catch key/name mismatches early.
            std::fprintf(stderr,
                         "[ResourcesManager] Failed to resolve texture key '%s'.\n",
                         key.c_str());
            return 0;
        }

        // 3. Upload through the abstract renderer (no paths cross this line).
        TextureHandle handle =
            renderer_.createTextureFromMemory(bytes.data(), bytes.size());

        if (handle != 0) textureCache_[key] = handle;
        return handle;
    }

    std::string ResourcesManager::devPathFor(const std::string& key) {
        // Single source of truth for the dev on-disk layout:
        //   <assetsRoot>/<key>[.png]
        // The assets root is configurable via World::setAssetsRoot(), so the
        // engine never hard-codes the game's folder and never depends on the CWD.
        std::string path = World::instance().getAssetsRoot();
        if (!path.empty() && path.back() != '/') path += '/';
        path += key;

        // Append .png only if the key does not already carry an extension.
        const bool hasExt =
            (key.size() >= 4 &&
             (key.compare(key.size() - 4, 4, ".png") == 0 ||
              key.compare(key.size() - 4, 4, ".bmp") == 0));
        if (!hasExt) path += ".png";

        return path;
    }

    std::vector<uint8_t> ResourcesManager::readFileToBuffer(const std::string& path) {
            // Open in binary mode so no newline translation corrupts the image.
            std::FILE* f = std::fopen(path.c_str(), "rb");
            if (!f) return {};

            // Seek to the end to get the size, then rewind.
            std::fseek(f, 0, SEEK_END);
            const long size = std::ftell(f);
            std::fseek(f, 0, SEEK_SET);
            if (size <= 0) { std::fclose(f); return {}; }

            std::vector<uint8_t> buffer(static_cast<std::size_t>(size));
            const std::size_t read = std::fread(buffer.data(), 1, buffer.size(), f);
            std::fclose(f);

            if (read != buffer.size()) return {};   // partial read = failure
            return buffer;
        }

        
        std::vector<std::string> ResourcesManager::getScriptNames() {
            std::vector<std::string> names;

            if (!World::instance().getDevMode()) {
                return names;   // TODO(pack)
            }

            std::string dir = World::instance().getAssetsRoot();
            if (!dir.empty() && dir.back() != '/') dir += '/';
            dir += "scripts";

    #ifdef _WIN32
            const std::string pattern = dir + "/*.py";
            WIN32_FIND_DATAA findData;
            HANDLE hFind = FindFirstFileA(pattern.c_str(), &findData);
            if (hFind == INVALID_HANDLE_VALUE) {
                std::fprintf(stderr,
                            "[ResourcesManager] Scripts directory not found or empty: %s\n",
                            dir.c_str());
                return names;
            }

            do {
                if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
                std::string fileName = findData.cFileName;
                const std::string ext = ".py";
                if (fileName.size() <= ext.size() ||
                    fileName.compare(fileName.size() - ext.size(), ext.size(), ext) != 0) {
                    continue;
                }
                names.push_back(fileName.substr(0, fileName.size() - ext.size()));
            } while (FindNextFileA(hFind, &findData));

            FindClose(hFind);
    #else
            std::fprintf(stderr,
                        "[ResourcesManager] getScriptNames: non-Windows enumeration "
                        "not implemented.\n");
    #endif

            return names;
        }
    
    std::vector<uint8_t> ResourcesManager::loadLevelBytes(const std::string& key) {
        // Same shape as loadTexture(): resolve raw bytes by mode, share the
        // decoding step (here: the parse) downstream. No cache: a level is
        // loaded once and built into the Scene, so caching bytes adds no value.

        if (World::instance().getDevMode()) {
            // DEV: logical key -> disk path by convention.
            return readFileToBuffer(devLevelPathFor(key));
        }

        /****************************************** 
            RELEASE: the SAME key is the pack index key.
            TODO(pack): return pack_.extract(key);
            TODO(cook): like Unity, the SHIPPED level should eventually be a
            BINARY form produced by a build/cook step from levels/<key>.json.
            That conversion runs OUTSIDE the runtime. The runtime only ever deserializes bytes (see SceneManager::deserializeLevel). Authoring stays JSON/YAML. For now, release ships JSON text inside the pack.
        
        ********************************************/

        return {};

    }


    bool ResourcesManager::loadEventRegistry() {
        // 1) Clean slate: a failed load must never leave stale schemas behind.
        EventRegistry& registry = EventRegistry::instance();
        registry.clear();

        // 2) Resolve the raw bytes with the same mode-aware helper as everything else.
        const std::vector<uint8_t> bytes = loadProjectBytes();
        if (bytes.empty()) {
            std::fprintf(stderr,
                         "[ResourcesManager] project.json not found or empty (%s).\n",
                         devProjectPathFor().c_str());
            return false;
        }

        // 3) Parse. Malformed JSON is reported, not thrown: a broken project file must not crash the runtime at startup.
        nlohmann::json project;
        try {
            project = nlohmann::json::parse(bytes.begin(), bytes.end());
        } catch (const nlohmann::json::exception& e) {
            std::fprintf(stderr,
                         "[ResourcesManager] Failed to parse project.json: %s\n",
                         e.what());
            return false;
        }

        // 4) "game_events" is optional: a project with no events is valid.
        if (!project.contains("game_events")) return true;
        if (!project["game_events"].is_object()) {
            std::fprintf(stderr,
                         "[ResourcesManager] \"game_events\" must be a JSON object.\n");
            return false;
        }

        // 5) Flatten each event's "payload" object into FieldTypes
        //    (field name -> type string). addEvent() validates the type names.
        for (const auto& [eventName, definition] : project["game_events"].items()) {
            EventRegistry::FieldTypes fields;

            if (definition.is_object() && definition.contains("payload") &&
                definition["payload"].is_object()) {
                for (const auto& [fieldName, typeValue] : definition["payload"].items()) {
                    // Non-string type values are coerced to "unknown" so
                    // addEvent() rejects them with a consistent message.
                    fields[fieldName] = typeValue.is_string()
                        ? typeValue.get<std::string>()
                        : std::string("unknown");
                }
            }

            if (!registry.addEvent(eventName, fields)) {
                std::fprintf(stderr,
                             "[ResourcesManager] Rejected event '%s' (invalid schema).\n",
                             eventName.c_str());
            }
        }

        return true;
    }

    std::vector<uint8_t> ResourcesManager::loadProjectBytes() {
        // Same shape as loadLevelBytes(): resolve raw bytes by mode; the parse
        // happens downstream. No cache: the project file is read once at startup.
        if (World::instance().getDevMode()) {
            return readFileToBuffer(devProjectPathFor());
        }

        // RELEASE: TODO(pack) return pack_.extract("project");
        return {};
    }

    std::string ResourcesManager::devLevelPathFor(const std::string& key) {
        /*
        
            Single source of truth for the dev on-disk level layout:
                <levelsRoot>/<key>[.json]
            The root is configurable via World::setLevelsRoot(), so the engine
            never hard-codes the game's folder nor depends on the CWD.
        
        */

        std::string path = World::instance().getLevelsRoot();
        if (!path.empty() && path.back() != '/') path += '/';
        path += key;

        // Append .json only if the key does not already carry the extension.
        const bool hasExt =
            (key.size() >= 5 && key.compare(key.size() - 5, 5, ".json") == 0);
        if (!hasExt) path += ".json";

        return path;
    }

    

    std::string ResourcesManager::devProjectPathFor() {
        // Single source of truth for the dev on-disk project layout:
        //   <projectConfigRoot>/project.json
        // The root is configured via World::setProjectConfigRoot() (see main.cpp),
        // so the engine never hard-codes the game folder nor depends on the CWD.
        std::string root = World::instance().getProjectConfigRoot();
        if (!root.empty() && root.back() != '/') root += '/';
        return root + "project.json";
    }

    void ResourcesManager::clear() {
        for (const auto& [path, handle] : textureCache_) {
            renderer_.destroyTexture(handle);
        }
        textureCache_.clear();
    }

} // namespace aurora