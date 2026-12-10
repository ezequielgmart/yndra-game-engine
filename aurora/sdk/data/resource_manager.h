#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "systems/render/render_types.h"  // TextureHandle (no IRenderer dependency)


namespace aurora {

    class IRenderer;   // forward declaration: only referenced by reference

    class ResourcesManager {
    public:
        // The manager needs the abstract renderer to upload textures,
        // but it does NOT know SDL. Passed by reference; caller owns it.
        explicit ResourcesManager(IRenderer& renderer);

        // Returns a cached handle for the path, or 0 on failure.
        TextureHandle loadTexture(const std::string& path);

        // Frees every cached texture (call during shutdown, BEFORE the
        // renderer is destroyed).
        void clear();

    private:
    
        // DEV ONLY: logical key -> real disk path, by convention.
        // Convention: <assetsRoot>/<key>.png (extension appended if missing).
        // This is the ONLY place the engine assumes an on-disk layout.
        static std::string devPathFor(const std::string& key);
        
        // Reads an entire file into memory (DEV mode path). Produces the same
        // std::vector<uint8_t> that pack.extract() will produce in release,
        // so the decode/upload step is shared by both modes.
        static std::vector<uint8_t> readFileToBuffer(const std::string& path);

        IRenderer& renderer_;
        std::unordered_map<std::string, TextureHandle> textureCache_;
        // TODO(release): packer instance here, e.g. PackFile pack_;
    };

} // namespace aurora