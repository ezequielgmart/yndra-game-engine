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

    void ResourcesManager::clear() {
        for (const auto& [path, handle] : textureCache_) {
            renderer_.destroyTexture(handle);
        }
        textureCache_.clear();
    }

} // namespace aurora