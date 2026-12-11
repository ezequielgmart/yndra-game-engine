#include "resource_manager.h"
#include "systems/render/IRenderer.h"
#include "world/world.h"

#include <cstdio>
#include <vector>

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


    void ResourcesManager::clear() {
        for (const auto& [path, handle] : textureCache_) {
            renderer_.destroyTexture(handle);
        }
        textureCache_.clear();
    }

} // namespace aurora