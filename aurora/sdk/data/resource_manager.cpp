// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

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

    std::unordered_map<std::string, ResourcesManager::AssetEntry>
    ResourcesManager::assets_;
    std::unordered_map<std::string, std::string> ResourcesManager::textureModuleByShort_;
    std::unordered_map<std::string, std::string> ResourcesManager::audioModuleByShort_;
    std::unordered_map<std::string, std::string> ResourcesManager::fontModuleByShort_;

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

std::string ResourcesManager::devFontPathFor(const std::string& key) {
    const std::string path =
        findAssetPathInDomain(AssetKind::Font, key);
    if (path.empty()) {
        std::fprintf(stderr,
            "[ResourcesManager] Font key '%s' not found in assets_index.json.\n",
            key.c_str());
        return {};
    }
    return path;
}

std::string ResourcesManager::devPathFor(const std::string& key) {
    // Single source of truth in dev mode: the scan index, not conventions.
    const std::string path =
        findAssetPathInDomain(AssetKind::Texture, key);
    if (path.empty()) {
        std::fprintf(stderr,
            "[ResourcesManager] Texture key '%s' not found in assets_index.json.\n",
            key.c_str());
        return {};
    }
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
    names.reserve(prefabModuleByType_.size());
    for (const auto& [stem, _] : prefabModuleByType_) names.push_back(stem);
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

    
    /* 

        DEV convention for audio: <assetsRoot>/audio/<key>.{wav|ogg}

         Same contract as devPathFor / devFontPathFor / devPrefabPathFor: the
         assets root comes from World (already resolved from project.json by
         loadProjectConfig -> applyProjectConfig) 
    
    */

    std::string ResourcesManager::devAudioPathFor(const std::string& key) {
        const std::string path =
            findAssetPathInDomain(AssetKind::Audio, key);
        if (path.empty()) {
            std::fprintf(stderr,
                "[ResourcesManager] Audio key '%s' not found in assets_index.json.\n",
                key.c_str());
            return {};
        }
        return path;
    }
    // Lowercase copy of an extension for case-insensitive comparisons
    // (Windows filenames are case-insensitive: "Jump.WAV" == "jump.wav").
    inline std::string lowerExt(const std::string& e) {
        std::string out = e;
        for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return out;
    }

    
    // Audio collision tie-breaker (documented, deterministic): when the same
    // short name exists as both .wav and .ogg, .wav wins. Returns -1/0/1.
    inline int audioExtRank(const std::string& ext) {
        return (ext == "wav") ? 0 : (ext == "ogg") ? 1 : 2;
    }

    // strip a trailing ".ext" from a filename, returns the stem and writes ext.
    inline std::string splitExt(const std::string& filename, std::string& outExt) {
        const std::size_t dot = filename.find_last_of('.');
        if (dot == std::string::npos) { outExt.clear(); return filename; }
        outExt = lowerExt(filename.substr(dot + 1));
        return filename.substr(0, dot);
    }

    void ResourcesManager::scanAssets() {
    // 1) Clean slate: every scan rebuilds from disk.
    assets_.clear();
    textureModuleByShort_.clear();
    audioModuleByShort_.clear();
    fontModuleByShort_.clear();
    scriptModuleByType_.clear();
    prefabModuleByType_.clear();
    scriptFolders_.clear();

    if (!World::instance().getDevMode()) return;  // TODO(pack)

    const std::string assetsRoot = World::instance().getAssetsRoot();

    // Per-domain folder lists for the derived script/prefab views.
    std::vector<std::string> scriptFolders, prefabFolders;

#ifdef _WIN32
    // Iterative recursive walk of <assetsRoot>/ (relFolder "" = root).
    std::vector<std::string> pending{ "" };

    while (!pending.empty()) {
        const std::string relFolder = pending.back();
        pending.pop_back();

        const std::string absFolder =
            relFolder.empty() ? assetsRoot : joinPath(assetsRoot, relFolder);

        WIN32_FIND_DATAA fd;
        HANDLE h = FindFirstFileA(joinPath(absFolder, "*").c_str(), &fd);
        if (h == INVALID_HANDLE_VALUE) {
            if (relFolder.empty()) {
                std::fprintf(stderr,
                    "[ResourcesManager] Assets directory not found or empty: %s\n",
                    assetsRoot.c_str());
            }
            continue;
        }

        do {
            const std::string entry = fd.cFileName;

                if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                    if (isSkippedFolder(entry)) continue;
                    const std::string child =
                        relFolder.empty() ? entry : relFolder + "/" + entry;

                    // Derived script/prefab folder views. These lists hold folders
                    // RELATIVE to scripts/ and prefabs/ respectively (same shape the old
                    // getScriptNames() produced: "" root children, "player", "objs/ball").
                    // NOTE: we only add a sub-folder when it is STRICTLY INSIDE scripts/
                    // or prefabs/ (child.rfind("scripts/",0)==0 guarantees length > 8,
                    // so substr(8) is always valid). The root "scripts" folder itself is
                    // skipped on purpose — it is not a sys.path entry.
                    const bool insideScripts  = child.rfind("scripts/",  0) == 0;
                    const bool insidePrefabs  = child.rfind("prefabs/",  0) == 0;

                    if (insideScripts) scriptFolders.push_back(child.substr(8));  // 8 == len("scripts/")
                    if (insidePrefabs) prefabFolders.push_back(child.substr(8));  // 8 == len("prefabs/")

                    pending.push_back(child);
                    continue;
                }

            // ---- classify the file by domain + extension ----
            std::string ext;
            const std::string stem = splitExt(entry, ext);

            const bool underScripts = (relFolder.rfind("scripts", 0) == 0);
            const bool underPrefabs = (relFolder.rfind("prefabs", 0) == 0);

            AssetKind kind;
            bool skip = false;

            if (underScripts && ext == "py") {
                kind = AssetKind::Script;
            } else if (underPrefabs && ext == "json") {
                if (relFolder == "prefabs" && stem == "prefabs_index") {
                    skip = true;                      // never index ourselves
                } else {
                    kind = AssetKind::Prefab;
                }
            } else if (ext == "png" || ext == "bmp") {
                kind = AssetKind::Texture;
            } else if (ext == "wav" || ext == "ogg") {
                kind = AssetKind::Audio;
            } else if (ext == "ttf") {
                kind = AssetKind::Font;
            } else {
                skip = true;                          // unknown -> ignore
            }
            if (skip) continue;

            // --------------------------------------------------------------
            //  `module` MUST be RELATIVE TO ITS DOMAIN ROOT, because the
            //  consumers already prepend that root themselves:
            //    - PythonEngine adds `assets/scripts` to sys.path and imports
            //      "<module>" -> expects "player/PaddleController", NOT
            //      "scripts/player/PaddleController" (else: scripts/scripts/...).
            //    - devPrefabPathFor(module) builds assets/prefabs/<module>.json
            //      -> expects "BrickBase", NOT "prefabs/BrickBase".
            //  Textures/audio/fonts keep their folder path as-is (e.g.
            //  "sprites/paddle_white") since their loader does not add one.
            // --------------------------------------------------------------
            std::string domainFolder = relFolder;   // folder relative to its domain
            if (kind == AssetKind::Script) {
                // relFolder is "scripts" or "scripts/*" -> drop "scripts/"
                domainFolder = (relFolder == "scripts")
                    ? std::string()
                    : relFolder.substr(8);          // len("scripts/") == 8
            } else if (kind == AssetKind::Prefab) {
                // relFolder is "prefabs" or "prefabs/*" -> drop "prefabs/"
                domainFolder = (relFolder == "prefabs")
                    ? std::string()
                    : relFolder.substr(8);          // len("prefabs/") == 8
            }

            // Module for the per-domain maps (relative to domain root).
            const std::string module =
                domainFolder.empty() ? stem : domainFolder + "/" + stem;
            const std::string modulePath = module + "." + ext;   // unused for assets_

            // Master key in assets_ KEEPS the domain prefix so a script and a
            // prefab (or an asset) with the same stem never collide globally.
            const std::string masterPrefix =
                (kind == AssetKind::Script) ? "scripts/" :
                (kind == AssetKind::Prefab) ? "prefabs/" : std::string();

            // AssetEntry keeps the FULL path relative to assets/ for diagnostics
            // (e.g. "scripts/player/PaddleController.py") while `module` stays
            // relative to the domain root for the loaders/maps.
            const std::string fullRelPath =
                relFolder.empty() ? (stem + "." + ext)
                                  : relFolder + "/" + stem + "." + ext;

            AssetEntry e{ stem, module, domainFolder, fullRelPath, ext, kind };
            const std::string masterKey = masterPrefix + module;

            auto it = assets_.find(masterKey);
            if (it != assets_.end()) {
                // Audio has a documented deterministic tie-breaker: .wav wins
                // over .ogg; other domains keep the first one found.
                bool replace = false;
                if (kind == AssetKind::Audio &&
                    audioExtRank(ext) < audioExtRank(it->second.ext)) {
                    replace = true;
                }
                std::fprintf(stderr,
                    "[ResourcesManager] Duplicate short name '%s' in domain "
                    "(kept '%s', ignored '%s').\n",
                    stem.c_str(), it->second.path.c_str(), modulePath.c_str());
                if (!replace) continue;
            }

            assets_[masterKey] = e;

            // Fill the per-domain short-name maps + the legacy domain maps.
            if (kind == AssetKind::Texture)      textureModuleByShort_[stem] = module;
            else if (kind == AssetKind::Audio)   audioModuleByShort_[stem]   = module;
            else if (kind == AssetKind::Font)    fontModuleByShort_[stem]    = module;
            else if (kind == AssetKind::Script)  scriptModuleByType_[stem]   = module;
            else if (kind == AssetKind::Prefab)  prefabModuleByType_[stem]   = module;

        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
#else
    std::fprintf(stderr,
        "[ResourcesManager] scanAssets: non-Windows enumeration not implemented.\n");
#endif

    scriptFolders_ = scriptFolders;

    // 2) Write the master index (source of truth).
    {
        nlohmann::json index;
        index["version"] = 1;
        index["root"]    = "assets";
        index["assets"]  = nlohmann::json::array();

        for (const auto& [key, e] : assets_) {
            const char* kindName =
                e.kind == AssetKind::Texture ? "texture" :
                e.kind == AssetKind::Audio   ? "audio"   :
                e.kind == AssetKind::Font    ? "font"    :
                e.kind == AssetKind::Script  ? "script"  : "prefab";
            index["assets"].push_back({
                { "name",   e.name },
                { "module", e.module },
                { "folder", e.folder },
                { "path",   e.path },
                { "ext",    e.ext },
                { "kind",   kindName }
            });
        }

        const std::string indexPath = joinPath(assetsRoot, "assets_index.json");
        std::FILE* out = std::fopen(indexPath.c_str(), "wb");
        if (out) {
            const std::string text = index.dump(/*indent=*/2);
            std::fwrite(text.data(), 1, text.size(), out);
            std::fclose(out);
        } else {
            std::fprintf(stderr,
                "[ResourcesManager] Could not write asset index: %s\n",
                indexPath.c_str());
        }
    }

    // 3) Legacy derived views (kept for compatibility with existing tooling).
    //    They are produced FROM the maps above, never from a second scan.
    {
        nlohmann::json idx;
        idx["version"] = 1;
        idx["root"]    = "scripts";
        idx["folders"] = scriptFolders;
        idx["scripts"] = nlohmann::json::array();
        for (const auto& [stem, module] : scriptModuleByType_) {
            const std::size_t s = module.find_last_of('/');
            idx["scripts"].push_back({
                { "name",   stem },
                { "module", module },
                { "folder", s == std::string::npos ? "" : module.substr(0, s) },
                { "path",   module + ".py" }
            });
        }
        const std::string p = joinPath(joinPath(assetsRoot, "scripts"),
                                       "scripts_index.json");
        if (std::FILE* o = std::fopen(p.c_str(), "wb")) {
            const std::string t = idx.dump(2);
            std::fwrite(t.data(), 1, t.size(), o);
            std::fclose(o);
        }
    }
    {
        nlohmann::json idx;
        idx["version"] = 1;
        idx["root"]    = "prefabs";
        idx["folders"] = prefabFolders;
        idx["prefabs"] = nlohmann::json::array();
        for (const auto& [stem, module] : prefabModuleByType_) {
            const std::size_t s = module.find_last_of('/');
            idx["prefabs"].push_back({
                { "name",   stem },
                { "module", module },
                { "folder", s == std::string::npos ? "" : module.substr(0, s) },
                { "path",   module + ".json" }
            });
        }
        const std::string p = joinPath(joinPath(assetsRoot, "prefabs"),
                                       "prefabs_index.json");
        if (std::FILE* o = std::fopen(p.c_str(), "wb")) {
            const std::string t = idx.dump(2);
            std::fwrite(t.data(), 1, t.size(), o);
            std::fclose(o);
        }
    }
}

std::string ResourcesManager::findAssetPathInDomain(
        ResourcesManager::AssetKind kind, const std::string& key)  {
    // Try the short-name maps first (handles "paddle_white", "jump", ...).
    const std::unordered_map<std::string, std::string>* byShort =
        kind == AssetKind::Texture ? &textureModuleByShort_ :
        kind == AssetKind::Audio   ? &audioModuleByShort_   :
        kind == AssetKind::Font    ? &fontModuleByShort_    : nullptr;

    // Normalize: drop any trailing extension the caller may have appended.
    std::string probe = key;
    const std::size_t dot = probe.find_last_of('.');
    if (dot != std::string::npos && probe.find_last_of('/') < dot)
        probe = probe.substr(0, dot);

    // Direct module match first ("sprites/paddle_white"), else short name.
    const std::string prefix =
        kind == AssetKind::Script ? "scripts/" :
        kind == AssetKind::Prefab ? "prefabs/" : std::string();

    auto it = assets_.find(prefix + probe);
    if (it != assets_.end() && it->second.kind == kind)
        return joinPath(World::instance().getAssetsRoot(), it->second.path);

    if (byShort) {
        auto s = byShort->find(probe);
        if (s != byShort->end()) {
            auto e = assets_.find(s->second);   // audio/texture module is its own master key
            if (e == assets_.end()) {
                // textures/fonts are not prefixed; audio is not either.
                for (const auto& [k, v] : assets_) {
                    if (v.kind == kind && v.module == s->second)
                        return joinPath(World::instance().getAssetsRoot(), v.path);
                }
            } else {
                return joinPath(World::instance().getAssetsRoot(), e->second.path);
            }
        }
    }
    return std::string();   // not found -> strict callers log an error
}

    std::vector<uint8_t> ResourcesManager::loadAudioBytes(const std::string& key) {
        // Same shape as loadLevelBytes()/loadPrefabBytes(): resolve raw bytes
        // by mode; the decode happens downstream (SDLAudio).
        if (World::instance().getDevMode()) {
            return readFileToBuffer(devAudioPathFor(key));
        }

        // RELEASE: TODO(pack) return pack_.extract(key);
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

       std::vector<std::string> ResourcesManager::getScriptNames() {
            // No scan here: scanAssets() already filled scriptModuleByType_.
            std::vector<std::string> names;
            names.reserve(scriptModuleByType_.size());
            for (const auto& [stem, _] : scriptModuleByType_) names.push_back(stem);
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