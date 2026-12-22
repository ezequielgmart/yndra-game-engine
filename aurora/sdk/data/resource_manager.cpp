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

// =====================================================================
//  Script discovery: recursive scan + index writing + module resolution
// =====================================================================
//
//  Added for modular scripts (scripts organised in N sub-folders).
//
//  Design notes:
//   - We keep using the Win32 find API (no <filesystem>) for the MinGW
//     linking quirk documented at the top of this file.
//   - The scan is RECURSIVE and folder names are NEVER hardcoded: a new
//     sub-folder is picked up automatically on the next run.
//   - The engine is the single source of truth: every scan rewrites
//     <assetsRoot>/scripts/scripts_index.json.
//   - Duplicate SHORT names (same stem in two folders) are an error: the
//     first wins and the duplicate is reported and skipped.
// =====================================================================
namespace {

    // Joins a base path with a child segment using '/', keeping exactly one
    // separator (Win32 accepts both '/' and '\\').
    std::string joinPath(const std::string& base, const std::string& child) {
        if (base.empty()) return child;
        if (base.back() == '/') return base + child;
        return base + "/" + child;
    }

    // True for the folder entries we must not descend into.
    bool isSkippedFolder(const std::string& name) {
        return name.empty() || name == "." || name == ".." ||
               name == "__pycache__";
    }

} // namespace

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

       // ---------------------------------------------------------------------
    //  loadFont: logical key + size -> FontHandle (cached)
    // ---------------------------------------------------------------------
    FontHandle ResourcesManager::loadFont(const std::string& fontKey, int fontSize) {
        // 1) Cache hit: same (key, size) -> same FontHandle, no re-parse.
        //    Compose a compound key using '|' as the separator (safe for file
        //    stems — see comment on the field in resource_manager.h).
        const std::string cacheKey = fontKey + "|" + std::to_string(fontSize);
        auto it = fontCache_.find(cacheKey);
        if (it != fontCache_.end()) return it->second;

        // 2) Resolve RAW BYTES by mode (same shape as loadTexture).
        std::vector<uint8_t> bytes;
        if (World::instance().getDevMode()) {
            bytes = readFileToBuffer(devFontPathFor(fontKey));
        } else {
            // RELEASE: TODO(pack) — extract font bytes from the pack, keyed by
            // "<fontKey>:<size>" (size matters: same font at a larger size may
            // have been pre-baked by the cooker).
            // bytes = pack_.extract("fonts/" + cacheKey + ".ttf");
        }

        if (bytes.empty()) {
            std::fprintf(stderr,
                         "[ResourcesManager] Failed to load font '%s' (size %d).\n",
                         fontKey.c_str(), fontSize); 
            return 0;
        }

        // 3) Upload through the abstract renderer (no paths cross this line).
        //    The renderer receives raw .ttf bytes + the point size and returns
        //    a FontHandle it owns internally. Same shape as loadTexture's
        //    createTextureFromMemory call below.
        FontHandle handle =
            renderer_.createFontFromMemory(bytes.data(), bytes.size(), fontSize);

        if (handle == 0) {
            std::fprintf(stderr,
                         "[ResourcesManager] Renderer rejected font '%s' (size %d).\n",
                         fontKey.c_str(), fontSize);
            return 0;
        }

        // 4) Cache and return. The handle is valid until clear().
        fontCache_[cacheKey] = handle;
        return handle;
    }

    // ---------------------------------------------------------------------
    //  devFontPathFor: DEV-only logical key -> on-disk font path.
    //  Convention: <assetsRoot>/<key>[.ttf]  (extension appended if missing).
    //  Mirrors devPathFor (textures) but with ".ttf" instead of ".png"/".bmp".
    // ---------------------------------------------------------------------
    std::string ResourcesManager::devFontPathFor(const std::string& key) {
        std::string path = World::instance().getAssetsRoot();
        if (!path.empty() && path.back() != '/') path += '/';
        path += key;

        // Append .ttf only if the key does not already carry the extension.
        const bool hasExt =
            (key.size() >= 4 && key.compare(key.size() - 4, 4, ".ttf") == 0);
        if (!hasExt) path += ".ttf";

        return path;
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


    bool ResourcesManager::loadProjectConfig(ProjectConfigData& outConfig) {
        // 1) Resolve raw bytes (DEV -> disk, REL -> pack). Same helper as the rest.
        const std::vector<uint8_t> bytes = loadProjectBytes();
        if (bytes.empty()) {
            std::fprintf(stderr,
                         "[ResourcesManager] project.json not found or empty (%s).\n",
                         devProjectPathFor().c_str());
            return false;
        }

        // 2) Parse. A malformed file is reported, not thrown, so the runtime
        //    can fall back to World's built-in defaults instead of crashing.
        nlohmann::json project;
        try {
            project = nlohmann::json::parse(bytes.begin(), bytes.end());
        } catch (const nlohmann::json::exception& e) {
            std::fprintf(stderr,
                         "[ResourcesManager] Failed to parse project.json: %s\n",
                         e.what());
            return false;
        }

        // 3) Extract only the fields World owns. Each read is guarded so a
        //    partial/garbage file still produces a usable config (defaults kept).

        if (project.contains("project_name") && project["project_name"].is_string()) {
            outConfig.project_name = project["project_name"].get<std::string>();
        }

        if (project.contains("width") && project["width"].is_number_integer()) {
            outConfig.width = project["width"].get<int>();
        }
        if (project.contains("height") && project["height"].is_number_integer()) {
            outConfig.height = project["height"].get<int>();
        }

        if (project.contains("game_scene_boot") && project["game_scene_boot"].is_string()) {
            outConfig.game_scene_boot = project["game_scene_boot"].get<std::string>();
        }

        auto resolveFromProjectRoot = [](const std::string& rawPath) -> std::string {
            // Absolute path -> return unchanged.
            if (!rawPath.empty() &&
                (rawPath[0] == '/' ||
                (rawPath.size() >= 2 && rawPath[1] == ':'))) {
                return rawPath;
            }

            // Derive the project root = config root with its last segment removed.
            std::string projectRoot = World::instance().getProjectConfigRoot();
            if (!projectRoot.empty() && projectRoot.back() == '/')
                projectRoot.pop_back();                         // trim trailing '/'
            const std::size_t slash = projectRoot.find_last_of('/');
            projectRoot = (slash == std::string::npos)
                ? std::string()
                : projectRoot.substr(0, slash);                 // drop ".../config"

            if (projectRoot.empty()) return rawPath;            // cannot resolve
            if (rawPath.empty())     return projectRoot;
            return projectRoot + "/" + rawPath;
        };

        // paths.* : assets / levels are resolved relative to the project root
        // and applied. config is read but ignored downstream
        // (see World::applyProjectConfig) to keep path resolution stable.
        if (project.contains("paths") && project["paths"].is_object()) {
            const auto& paths = project["paths"];
            if (paths.contains("assets") && paths["assets"].is_string()) {
                outConfig.assets_root =
                    resolveFromProjectRoot(paths["assets"].get<std::string>());
            }
            if (paths.contains("levels") && paths["levels"].is_string()) {
                outConfig.levels_root =
                    resolveFromProjectRoot(paths["levels"].get<std::string>());
            }
            if (paths.contains("config") && paths["config"].is_string()) {
                outConfig.config_root = paths["config"].get<std::string>();
            }
        }
        // scenes and game_events are NOT read here on purpose:
        //   game_events -> loadEventRegistry(); scenes -> SceneManager/loader.
        return true;
    }


    std::string ResourcesManager::findScriptModule(const std::string& typeName) {
        // The map is populated by getScriptNames(); if it was never called, or
        // the name is unknown, return an EMPTY string so the caller can log.
        auto it = scriptModuleByType_.find(typeName);
        if (it == scriptModuleByType_.end()) return std::string();
        return it->second;
    }


    std::vector<std::string> ResourcesManager::getScriptFolders() {
        // Copy so callers can iterate safely; populated by getScriptNames().
        return scriptFolders_;
    }

    /* 
    
       =====================================================================
        Prefabs: recursive scan of <assetsRoot>/prefabs (+ sub-folders)
       =====================================================================
        
        Mirrors getScriptNames() exactly, but for *.json prefab files and
        writing prefabs_index.json. Same Win32 find API (no <filesystem>,
        see the MinGW note at the top of this file).

    
    */
    std::vector<std::string> ResourcesManager::getPrefabNames() {
        std::vector<std::string> names;

        // Rebuild scan results from scratch on every call.
        prefabModuleByType_.clear();

        if (!World::instance().getDevMode()) {
            return names;   // TODO(pack)
        }

        const std::string prefabsRoot =
            joinPath(World::instance().getAssetsRoot(), "prefabs");

    #ifdef _WIN32
    
        std::vector<std::string> folders;          // relative to prefabs/
        std::vector<std::string> pending{ "" };    // "" = the root itself

        while (!pending.empty()) {
            const std::string relFolder = pending.back();
            pending.pop_back();

            const std::string absFolder = relFolder.empty()
                ? prefabsRoot
                : joinPath(prefabsRoot, relFolder);

            WIN32_FIND_DATAA findData;
            HANDLE hFind = FindFirstFileA(joinPath(absFolder, "*").c_str(), &findData);
            if (hFind == INVALID_HANDLE_VALUE) {
                if (relFolder.empty()) {
                    std::fprintf(stderr,
                        "[ResourcesManager] Prefabs directory not found or empty: %s\n",
                        prefabsRoot.c_str());
                }
                continue;
            }

            do {
                const std::string entry = findData.cFileName;

                if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                    if (isSkippedFolder(entry)) continue;
                    const std::string childRel = relFolder.empty()
                        ? entry
                        : relFolder + "/" + entry;
                    folders.push_back(childRel);   // for the index
                    pending.push_back(childRel);   // scan later
                    continue;
                }

                // Only *.json count as prefabs.
                if (entry.size() <= 5 ||
                    entry.compare(entry.size() - 5, 5, ".json") != 0) {
                    continue;
                }

                const std::string stem = entry.substr(0, entry.size() - 5);

                // The regenerated index itself lives in the prefabs root;
                // never treat it as a prefab.
                if (relFolder.empty() && stem == "prefabs_index") continue;

                const std::string module = relFolder.empty()
                    ? stem
                    : relFolder + "/" + stem;

                // Duplicate SHORT names are an error: first wins, later ignored.
                auto it = prefabModuleByType_.find(stem);
                if (it != prefabModuleByType_.end()) {
                    std::fprintf(stderr,
                        "[ResourcesManager] Duplicate prefab name '%s': already "
                        "registered as '%s.json'; ignoring '%s.json'.\n",
                        stem.c_str(), it->second.c_str(), module.c_str());
                    continue;
                }

                prefabModuleByType_.emplace(stem, module);
                names.push_back(stem);
            } while (FindNextFileA(hFind, &findData));

            FindClose(hFind);
        }
    #else
        std::fprintf(stderr,
                    "[ResourcesManager] getPrefabNames: non-Windows enumeration "
                    "not implemented.\n");
    #endif

        // Regenerate prefabs_index.json so it always mirrors the disk.
        {
            nlohmann::json index;
            index["version"] = 1;
            index["root"]    = "prefabs";
            index["folders"] = folders;
            index["prefabs"] = nlohmann::json::array();

            for (const std::string& stem : names) {
                const std::string module = prefabModuleByType_[stem];
                const std::size_t slash = module.find_last_of('/');
                const std::string folder = (slash == std::string::npos)
                    ? std::string()
                    : module.substr(0, slash);

                index["prefabs"].push_back({
                    { "name",   stem },
                    { "module", module },
                    { "folder", folder },
                    { "path",   module + ".json" }
                });
            }

            const std::string indexPath = joinPath(prefabsRoot, "prefabs_index.json");
            std::FILE* out = std::fopen(indexPath.c_str(), "wb");
            if (out) {
                const std::string text = index.dump(/*indent=*/2);
                std::fwrite(text.data(), 1, text.size(), out);
                std::fclose(out);
            } else {
                std::fprintf(stderr,
                    "[ResourcesManager] Could not write prefab index: %s\n",
                    indexPath.c_str());
            }
        }

        return names;
    }

    std::string ResourcesManager::findPrefabModule(const std::string& prefabName) {
        auto it = prefabModuleByType_.find(prefabName);
        if (it == prefabModuleByType_.end()) return std::string();
        return it->second;
    }

    std::string ResourcesManager::devPrefabPathFor(const std::string& module) {
        // Single source of truth for the dev on-disk prefab layout:
        //   <assetsRoot>/prefabs/<module>[.json]
        std::string path = joinPath(World::instance().getAssetsRoot(), "prefabs");
        path = joinPath(path, module);

        const bool hasExt =
            (module.size() >= 5 && module.compare(module.size() - 5, 5, ".json") == 0);
        if (!hasExt) path += ".json";
        return path;
    }

    std::vector<uint8_t> ResourcesManager::loadPrefabBytes(const std::string& prefabModule) {
        // Same shape as loadLevelBytes(): resolve raw bytes by mode; the
        // parse happens downstream (SceneManager).
        if (World::instance().getDevMode()) {
            return readFileToBuffer(devPrefabPathFor(prefabModule));
        }

        // RELEASE: TODO(pack) return pack_.extract("prefabs/" + prefabModule);
        return {};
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

        // =====================================================================
        //  getScriptNames() - recursive scan of <assetsRoot>/scripts (+ sub-dirs)
        // =====================================================================
        std::vector<std::string> ResourcesManager::getScriptNames() {
            std::vector<std::string> names;

            // Rebuild scan results from scratch on every call.
            scriptModuleByType_.clear();
            scriptFolders_.clear();

            if (!World::instance().getDevMode()) {
                return names;   // TODO(pack)
            }

            const std::string scriptsRoot =
                joinPath(World::instance().getAssetsRoot(), "scripts");

        #ifdef _WIN32
            // Iterative recursive scan to avoid stack depth issues. Each entry is a
            // sub-folder relative to scripts/ ("" means the root itself).
            std::vector<std::string> pending{ "" };

            while (!pending.empty()) {
                const std::string relFolder = pending.back();
                pending.pop_back();

                const std::string absFolder = relFolder.empty()
                    ? scriptsRoot
                    : joinPath(scriptsRoot, relFolder);

                WIN32_FIND_DATAA findData;
                HANDLE hFind = FindFirstFileA(joinPath(absFolder, "*").c_str(), &findData);
                if (hFind == INVALID_HANDLE_VALUE) {
                    if (relFolder.empty()) {
                        std::fprintf(stderr,
                            "[ResourcesManager] Scripts directory not found or empty: %s\n",
                            scriptsRoot.c_str());
                    }
                    continue;
                }

                do {
                    const std::string entry = findData.cFileName;

                    if (findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                        if (isSkippedFolder(entry)) continue;
                        const std::string childRel = relFolder.empty()
                            ? entry
                            : relFolder + "/" + entry;
                        scriptFolders_.push_back(childRel);   // for sys.path
                        pending.push_back(childRel);          // scan later
                        continue;
                    }

                    if (entry.size() <= 3 ||
                        entry.compare(entry.size() - 3, 3, ".py") != 0) {
                        continue;
                    }

                    const std::string stem = entry.substr(0, entry.size() - 3);
                    const std::string module = relFolder.empty()
                        ? stem
                        : relFolder + "/" + stem;

                    // Duplicate SHORT names are an error: first wins, later ignored.
                    auto it = scriptModuleByType_.find(stem);
                    if (it != scriptModuleByType_.end()) {
                        std::fprintf(stderr,
                            "[ResourcesManager] Duplicate script name '%s': already "
                            "registered as '%s.py'; ignoring '%s.py'.\n",
                            stem.c_str(), it->second.c_str(), module.c_str());
                        continue;
                    }

                    scriptModuleByType_.emplace(stem, module);
                    names.push_back(stem);
                } while (FindNextFileA(hFind, &findData));

                FindClose(hFind);
            }
        #else
            std::fprintf(stderr,
                        "[ResourcesManager] getScriptNames: non-Windows enumeration "
                        "not implemented.\n");
        #endif

            // Regenerate scripts_index.json so it always mirrors the disk.
            {
                nlohmann::json index;
                index["version"] = 1;
                index["root"]    = "scripts";
                index["folders"] = scriptFolders_;
                index["scripts"] = nlohmann::json::array();

                for (const std::string& stem : names) {
                    const std::string module = scriptModuleByType_[stem];
                    const std::size_t slash = module.find_last_of('/');
                    const std::string folder = (slash == std::string::npos)
                        ? std::string()
                        : module.substr(0, slash);

                    index["scripts"].push_back({
                        { "name",   stem },
                        { "module", module },
                        { "folder", folder },
                        { "path",   module + ".py" }
                    });
                }

                const std::string indexPath = joinPath(scriptsRoot, "scripts_index.json");
                std::FILE* out = std::fopen(indexPath.c_str(), "wb");
                if (out) {
                    const std::string text = index.dump(/*indent=*/2);
                    std::fwrite(text.data(), 1, text.size(), out);
                    std::fclose(out);
                } else {
                    std::fprintf(stderr,
                        "[ResourcesManager] Could not write script index: %s\n",
                        indexPath.c_str());
                }
            }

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
        // Textures: destroy every cached handle, then empty the map.
        for (const auto& [path, handle] : textureCache_) {
            renderer_.destroyTexture(handle);
        }
        textureCache_.clear();

        // Fonts: same pattern — the renderer owns the GPU/freetype resource,
        // we just hold the handles. Destroy in the same call so shutdown is
        // one shot and the ResourceManager is left in a clean state.
        for (const auto& [key, handle] : fontCache_) {
            renderer_.destroyFont(handle);
        }
        fontCache_.clear();
    }

} // namespace aurora