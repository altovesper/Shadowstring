#pragma once

#include <memory>
#include <string>
#include <unordered_map>

#include "core/ResourceHandles.hpp"

namespace ss {

// Owns every texture and shader. Callers borrow `const Texture2D*` that
// stays valid for the life of the cache (handles live in stable nodes).
class AssetCache {
public:
    explicit AssetCache(std::string root);
    AssetCache(const AssetCache&) = delete;
    AssetCache& operator=(const AssetCache&) = delete;

    const Texture2D* texture(const std::string& key);
    const Texture2D* cached(const std::string& key) const {
        auto it = textures_.find(key);
        return it == textures_.end() ? nullptr : &it->second->get();
    }
    const Texture2D* adopt(const std::string& key, Image image);  // generated textures
    const Shader* shader(const std::string& key);
    std::string path(const std::string& key) const { return root_ + key; }
    const std::string& root() const { return root_; }
    std::size_t textureCount() const { return textures_.size(); }

private:
    std::string root_;
    std::unordered_map<std::string, std::unique_ptr<TextureHandle>> textures_;
    std::unordered_map<std::string, std::unique_ptr<ShaderHandle>> shaders_;
};

}  // namespace ss
