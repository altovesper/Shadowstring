#include "core/AssetCache.hpp"

#include <string>

namespace ss {
namespace {

// Shaders are written once in GLSL ES 1.00 style. Desktop (GL 3.3) gets a
// small prelude that maps the old keywords onto GLSL 330.
#if defined(__EMSCRIPTEN__)
constexpr const char* kFragmentPrelude = "#version 100\nprecision mediump float;\n";
#else
constexpr const char* kFragmentPrelude =
    "#version 330\n"
    "#define varying in\n"
    "#define texture2D texture\n"
    "out vec4 shadowFragColor;\n"
    "#define gl_FragColor shadowFragColor\n";
#endif

}  // namespace

AssetCache::AssetCache(std::string root) : root_(std::move(root)) {}

const Texture2D* AssetCache::texture(const std::string& key) {
    if (auto it = textures_.find(key); it != textures_.end()) return &it->second->get();
    Texture2D tex = LoadTexture(path(key).c_str());
    if (!IsTextureValid(tex)) TraceLog(LOG_WARNING, "Missing texture: %s", key.c_str());
    SetTextureFilter(tex, TEXTURE_FILTER_POINT);
    auto handle = std::make_unique<TextureHandle>(tex);
    const Texture2D* out = &handle->get();
    textures_.emplace(key, std::move(handle));
    return out;
}

const Texture2D* AssetCache::adopt(const std::string& key, Image image) {
    Texture2D tex = LoadTextureFromImage(image);
    UnloadImage(image);
    SetTextureFilter(tex, TEXTURE_FILTER_POINT);
    auto handle = std::make_unique<TextureHandle>(tex);
    const Texture2D* out = &handle->get();
    textures_[key] = std::move(handle);
    return out;
}

const Shader* AssetCache::shader(const std::string& key) {
    if (auto it = shaders_.find(key); it != shaders_.end()) return &it->second->get();
    char* body = LoadFileText(path(key).c_str());
    std::string source = kFragmentPrelude;
    if (body != nullptr) {
        source += body;
        UnloadFileText(body);
    }
    Shader sh = LoadShaderFromMemory(nullptr, source.c_str());
    auto handle = std::make_unique<ShaderHandle>(sh);
    const Shader* out = &handle->get();
    shaders_.emplace(key, std::move(handle));
    return out;
}

}  // namespace ss
