// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "systems/render/render_types.h"  // TextureHandle (no IRenderer dependency)
#include "world/world.h"         

namespace aurora {

    class IRenderer;   // forward declaration: only referenced by reference

    class ResourcesManager {
    public:
        // The manager needs the abstract renderer to upload textures,
        // but it does NOT know SDL. Passed by reference; caller owns it.
        explicit ResourcesManager(IRenderer& renderer);

        // Returns a cached handle for the path, or 0 on failure.
        TextureHandle loadTexture(const std::string& path);

        // Returns a cached FontHandle for (logical key, size), or 0 on failure.
        FontHandle loadFont(const std::string& fontKey, int fontSize);

        /******************************* 
            mode-aware RAW BYTES of a level by logical key (e.g. "level_1").
            DEV  -> contents of <levelsRoot>/<key>.json
            REL  -> pack_.extract(key)  (TODO(pack) / TODO(cook) below)
            Returns an EMPTY vector on failure (caller reports the error).
            NOTE: this returns bytes, NOT a parsed tree. Turning bytes into a
            level is SceneManager's job (SceneManager::deserializeLevel).
        */
       
        std::vector<uint8_t> loadLevelBytes(const std::string& key);
        std::vector<uint8_t> loadProjectBytes(); // returns bytes, NOT a parsed tree; parsing is the caller's job.
        bool loadEventRegistry();

        // ---------------------------------------------------------------
        //  Unified asset scan (single source of truth in dev mode).
        //  Recursively walks <assetsRoot>/ once, classifies every file by
        //  extension/domain and regenerates assets/assets_index.json (plus
        //  the legacy scripts/prefabs views). Every other resolver reads from
        //  the maps filled here; call it ONCE at startup before any scene.
        // ---------------------------------------------------------------
        void scanAssets();

        /***************************************************************

            getScriptNames()
            -----------------
            Returns the SHORT (type) names of every Python script found by
            recursively scanning <assetsRoot>/scripts and ALL its
            sub-directories. Examples:
                "BallMotor"          (file at scripts/BallMotor.py)
                "PaddleController"   (file at scripts/player/PaddleController.py)

            These short names are what the level JSON uses as component `type`
            and what SceneManager registers in the ComponentRegistry. They do
            NOT contain the folder: the folder is an implementation detail
            resolved by findScriptModule().

            Rules:
              - Folders are discovered at runtime (never hardcoded): adding a
                new sub-folder needs no code change.
              - The engine is the single source of truth: on every scan it
                regenerates <assetsRoot>/scripts/scripts_index.json describing
                the discovered folders and scripts.
              - Duplicate short names (same file stem in two folders) are an
                error: the first is kept and the duplicate is reported/ignored.

        ****************************************************************/
        std::vector<std::string> getScriptNames();

        /***************************************************************

            findScriptModule(typeName)
            --------------------------
            Resolves a SHORT script name (the component `type` from the level
            JSON) to its Python module path, relative to <assetsRoot>/scripts.
            "PaddleController" -> "player/PaddleController"
            "BallMotor"        -> "BallMotor"
            Returns an EMPTY string when the name is unknown.

            Why a separate method: the registry key needs the SHORT name while
            Python's import needs the FOLDER-QUALIFIED module. One string
            cannot serve both once scripts live in sub-folders, so we split the
            two concerns.

        ****************************************************************/
        std::string findScriptModule(const std::string& typeName);

        /***************************************************************

            getScriptFolders()
            ------------------
            Returns every sub-directory (relative to <assetsRoot>/scripts)
            found during the recursive script scan, e.g. {"player","enemies"}.
            Filled by getScriptNames(); used by PythonEngine to add every
            folder to sys.path so scripts can keep doing plain
            `import BrickSpawner` regardless of the folder they live in.

        ****************************************************************/
        std::vector<std::string> getScriptFolders();

        // Recursively scans <assetsRoot>/prefabs (+ sub-folders) and regenerates
        // <assetsRoot>/prefabs/prefabs_index.json. Returns the SHORT names.
        std::vector<std::string> getPrefabNames();

        // Resolves a SHORT prefab name (the level's `prefab` string) to its
        // folder-qualified module, e.g. "Ball" -> "ball/Ball". Empty if unknown.
        std::string findPrefabModule(const std::string& prefabName);

        // Mode-aware RAW BYTES of a prefab by its folder-qualified module
        // (e.g. "ball/Ball"). DEV: <assetsRoot>/prefabs/<module>.json. Returns {}
        // on failure; parsing is the caller's (SceneManager) job.
        std::vector<uint8_t> loadPrefabBytes(const std::string& prefabModule);

        /***************************************************************

            Mode-aware RAW BYTES of an audio file by logical key (e.g.
            "sfx/bounce_paddle"). DEV: <assetsRoot>/audio/<key>.{wav|ogg}.
            REL: pack_.extract(key) (TODO). Returns {} on failure.
            No caching here: SDLAudio owns the Mix_Chunk cache by key.

        ****************************************************************/
        std::vector<uint8_t> loadAudioBytes(const std::string& key);

        
        static std::string devAudioPathFor(const std::string& key);
        
        // Parses project.json into a ProjectConfigData (name, display, boot key, paths).
        bool loadProjectConfig(ProjectConfigData& outConfig);
        
        //  Frees every cached texture (call during shutdown, BEFORE the renderer is destroyed).
        void clear();

    private:

        // One classified asset found during the scan.
        enum class AssetKind { Texture, Audio, Font, Script, Prefab };

        struct AssetEntry {
            std::string name;    // short name (stem, e.g. "PaddleController")
            std::string module;  // relative path without extension ("player/PaddleController")
            std::string folder;  // relative folder ("" for root)
            std::string path;    // relative path WITH extension ("player/PaddleController.py")
            std::string ext;     // lowercase extension without dot ("png", "wav", ...)
            AssetKind   kind;
        };

        // Master table keyed by "<domain>/<module>", e.g. "sprites/paddle_white".
        // This is the in-memory mirror of assets_index.json.
        
        static std::unordered_map<std::string, AssetEntry> assets_;
        static std::unordered_map<std::string, std::string> textureModuleByShort_;
        static std::unordered_map<std::string, std::string> audioModuleByShort_;
        static std::unordered_map<std::string, std::string> fontModuleByShort_;

        // Look up an asset path in a specific domain by full module OR short name.
        // Returns "" if not present (callers log an error -> strict mode).
        static std::string findAssetPathInDomain(AssetKind kind,
                                             const std::string& key);

        // Reads an entire file into memory (DEV mode path). Produces the same
        // std::vector<uint8_t> that pack.extract() will produce in release,
        // so the decode/upload step is shared by both modes.
        static std::vector<uint8_t> readFileToBuffer(const std::string& path);

        IRenderer& renderer_;
        std::unordered_map<std::string, TextureHandle> textureCache_;

        std::unordered_map<std::string, FontHandle> fontCache_;

        // Result of the last recursive script scan (filled by getScriptNames()).
        // scriptModuleByType_ maps SHORT name -> FOLDER-QUALIFIED module path.
        // scriptFolders_ holds every discovered sub-folder (relative to scripts).
        std::unordered_map<std::string, std::string> scriptModuleByType_;
        std::vector<std::string> scriptFolders_;

        static std::string devPrefabPathFor(const std::string& module); // DEV: <assetsRoot>/prefabs/<module>.json

        // ----- DEV PATHS --------------------------------------------------------------------------
        // DEV ONLY: logical key -> real disk path, by convention.

        static std::string devPathFor(const std::string& key);
        static std::string devFontPathFor(const std::string& key); 
        static std::string devLevelPathFor(const std::string& key);  
        static std::string devProjectPathFor();  
        
        std::unordered_map<std::string, std::string> prefabModuleByType_; // SHORT name -> module

        // ----- TODO(release): packer instance here, e.g. PackFile pack_;
    };

} // namespace aurora