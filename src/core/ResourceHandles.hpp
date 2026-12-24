#pragma once

#include <utility>

#include "raylib.h"

namespace ss {

// Move-only owners for raylib GPU resources. Copying is deleted so a
// texture or shader is unloaded exactly once.
template <typename T, void (*Unload)(T), bool (*IsValid)(T)>
class GpuHandle {
public:
    GpuHandle() = default;
    explicit GpuHandle(T resource) : resource_(resource), owns_(true) {}
    ~GpuHandle() { release(); }
    GpuHandle(const GpuHandle&) = delete;
    GpuHandle& operator=(const GpuHandle&) = delete;
    GpuHandle(GpuHandle&& o) noexcept : resource_(o.resource_), owns_(std::exchange(o.owns_, false)) {}
    GpuHandle& operator=(GpuHandle&& o) noexcept {
        if (this != &o) {
            release();
            resource_ = o.resource_;
            owns_ = std::exchange(o.owns_, false);
        }
        return *this;
    }

    const T& get() const { return resource_; }
    bool valid() const { return owns_ && IsValid(resource_); }

private:
    void release() {
        if (owns_) Unload(resource_);
        owns_ = false;
    }
    T resource_{};
    bool owns_ = false;
};

using TextureHandle = GpuHandle<Texture2D, UnloadTexture, IsTextureValid>;
using ShaderHandle = GpuHandle<Shader, UnloadShader, IsShaderValid>;
using RenderTarget = GpuHandle<RenderTexture2D, UnloadRenderTexture, IsRenderTextureValid>;

}  // namespace ss
