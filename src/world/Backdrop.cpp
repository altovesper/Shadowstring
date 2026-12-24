#include "world/Backdrop.hpp"

#include <cmath>
#include <string>

#include "core/AssetCache.hpp"
#include "core/Random.hpp"
#include "raylib.h"
#include "render/SpriteShader.hpp"

namespace ss {
namespace {

float valueNoise(float x, float y, int period, std::uint32_t seed) {
    int x0 = static_cast<int>(std::floor(x)), y0 = static_cast<int>(std::floor(y));
    float fx = x - static_cast<float>(x0), fy = y - static_cast<float>(y0);
    auto h = [&](int ix, int iy) {
        ix = ((ix % period) + period) % period;  // wraps, so the strip tiles seamlessly
        return static_cast<float>(hash2(ix, iy, seed) & 0xFFFFu) / 65535.0f;
    };
    float sx = fx * fx * (3.0f - 2.0f * fx), sy = fy * fy * (3.0f - 2.0f * fy);
    float a = lerp(h(x0, y0), h(x0 + 1, y0), sx);
    float b = lerp(h(x0, y0 + 1), h(x0 + 1, y0 + 1), sx);
    return lerp(a, b, sy);
}

Image makeMist(int w, int h) {
    Image img = GenImageColor(w, h, BLANK);
    auto* px = static_cast<Color*>(img.data);
    for (int y = 0; y < h; ++y) {
        // Thickest in the lower middle of the band, fading at both edges.
        float v = static_cast<float>(y) / static_cast<float>(h);
        float band = std::sin(v * 3.14159f);
        band *= band;
        for (int x = 0; x < w; ++x) {
            float n = 0.0f, amp = 0.6f, freq = 1.0f / 64.0f;
            int period = w / 64;
            for (int o = 0; o < 3; ++o) {
                n += amp * valueNoise(static_cast<float>(x) * freq, static_cast<float>(y) * freq * 2.0f, period, 77u + static_cast<std::uint32_t>(o));
                amp *= 0.5f;
                freq *= 2.0f;
                period *= 2;
            }
            float a = std::clamp((n - 0.35f) * 1.6f, 0.0f, 1.0f) * band;
            // Dither to 4 alpha steps so the mist stays pixel art, not a blur.
            static constexpr float bayer[4] = {0.0f, 0.5f, 0.75f, 0.25f};
            float q = std::floor(a * 4.0f + bayer[(x & 1) + ((y & 1) << 1)]) / 4.0f;
            px[y * w + x] = Color{255, 255, 255, static_cast<unsigned char>(std::clamp(q, 0.0f, 1.0f) * 255.0f)};
        }
    }
    return img;
}

Image makeGlow(int size) {
    Image img = GenImageColor(size, size, BLANK);
    auto* px = static_cast<Color*>(img.data);
    float r = static_cast<float>(size) * 0.5f;
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            float dx = (static_cast<float>(x) + 0.5f - r) / r, dy = (static_cast<float>(y) + 0.5f - r) / r;
            float d = std::sqrt(dx * dx + dy * dy);
            float a = std::clamp(1.0f - d, 0.0f, 1.0f);
            a = a * a * (3.0f - 2.0f * a);
            px[y * size + x] = Color{255, 255, 255, static_cast<unsigned char>(a * 255.0f)};
        }
    return img;
}

Image makeShafts(int w, int h) {
    // Slanted beams falling from the upper left, soft at the edges.
    Image img = GenImageColor(w, h, BLANK);
    auto* px = static_cast<Color*>(img.data);
    const float beams[4][2] = {{40.0f, 14.0f}, {96.0f, 22.0f}, {170.0f, 10.0f}, {230.0f, 18.0f}};
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            float u = static_cast<float>(x) - static_cast<float>(y) * 0.45f;
            float a = 0.0f;
            for (const auto& b : beams) {
                float d = std::fabs(u - b[0]) / b[1];
                a += std::clamp(1.0f - d, 0.0f, 1.0f);
            }
            float fade = 1.0f - static_cast<float>(y) / static_cast<float>(h);
            a = std::clamp(a * fade, 0.0f, 1.0f);
            px[y * w + x] = Color{255, 255, 255, static_cast<unsigned char>(a * 255.0f)};
        }
    return img;
}

std::string derivedKey(const ParallaxLayerRow& row) {
    return row.texture + "#y" + std::to_string(row.srcY) + "s" + std::to_string(row.scale) + (row.blur ? "b" : "");
}

const Texture2D* layerTexture(const ParallaxLayerRow& row, AssetCache& assets) {
    if (row.texture.rfind("procedural:", 0) == 0) return proceduralTexture(assets, row.texture);
    if (row.srcY == 0 && row.scale == 1 && !row.blur) return assets.texture(row.texture);
    // Cut a band from a larger painting, scale it by an integer and soften it.
    Image img = LoadImage(assets.path(row.texture).c_str());
    if (row.srcY > 0) ImageCrop(&img, {0.0f, static_cast<float>(row.srcY), static_cast<float>(img.width), static_cast<float>(img.height - row.srcY)});
    if (row.scale > 1) ImageResizeNN(&img, img.width * row.scale, img.height * row.scale);
    if (row.depthX > 1.0f) {
        // A layer in front of the play layer is a dark silhouette; tree trunks
        // in the source would read as flat slabs once darkened, so drop the
        // warm (bark and flower) pixels and keep the foliage.
        ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        auto* px = static_cast<Color*>(img.data);
        for (int i = 0; i < img.width * img.height; ++i)
            if (px[i].r > px[i].b + 12) px[i].a = 0;
    }
    if (row.blur) ImageBlurGaussian(&img, 1);
    return assets.adopt(derivedKey(row), img);
}

// The kelir: a shadow-puppet screen lit from behind by one lamp. Four
// stops from docs/ART_DIRECTION.md 2.3 (lamp, ember, ember-deep, #26110C).
Image makeKelir(int w, int h) {
    Image img = GenImageColor(w, h, BLANK);
    auto* px = static_cast<Color*>(img.data);
    const Color stops[4] = {{0xFF, 0xD9, 0xA0, 255}, {0xF0, 0xA0, 0x4B, 255}, {0x7A, 0x32, 0x1A, 255}, {0x26, 0x11, 0x0C, 255}};
    const float at[4] = {0.0f, 0.28f, 0.66f, 1.0f};
    float cx = static_cast<float>(w) * 0.5f, cy = static_cast<float>(h) * 0.42f;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float dx = (static_cast<float>(x) - cx) / (static_cast<float>(w) * 0.62f);
            float dy = (static_cast<float>(y) - cy) / (static_cast<float>(h) * 0.80f);
            float d = std::min(1.0f, std::sqrt(dx * dx + dy * dy));
            // Ordered 4x4 dither keeps the gradient on the pixel grid without banding.
            static constexpr int kBayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
            d = std::clamp(d + (static_cast<float>(kBayer[(y & 3) * 4 + (x & 3)]) / 16.0f - 0.5f) * 0.05f, 0.0f, 1.0f);
            int k = d < at[1] ? 0 : d < at[2] ? 1 : 2;
            float t = (d - at[k]) / (at[k + 1] - at[k]);
            const Color& a = stops[k];
            const Color& b = stops[k + 1];
            auto mixc = [t](unsigned char u, unsigned char v) {
                return static_cast<unsigned char>(static_cast<float>(u) + (static_cast<float>(v) - static_cast<float>(u)) * t);
            };
            px[y * w + x] = Color{mixc(a.r, b.r), mixc(a.g, b.g), mixc(a.b, b.b), 255};
        }
    }
    return img;
}

}  // namespace

const Texture2D* proceduralTexture(AssetCache& assets, const std::string& key) {
    std::string cacheKey = "procedural/" + key;
    if (const Texture2D* existing = assets.cached(cacheKey)) return existing;
    if (key == "procedural:mist") return assets.adopt(cacheKey, makeMist(512, 96));
    if (key == "procedural:glow") return assets.adopt(cacheKey, makeGlow(128));
    if (key == "procedural:shafts") return assets.adopt(cacheKey, makeShafts(320, 270));
    if (key == "procedural:kelir") return assets.adopt(cacheKey, makeKelir(300, 132));
    TraceLog(LOG_WARNING, "Unknown procedural texture %s", key.c_str());
    return assets.adopt(cacheKey, GenImageColor(1, 1, BLANK));
}

ParallaxLayer::ParallaxLayer(const ParallaxLayerRow& row, const Texture2D* texture, float fogAmount)
    : row_(&row), texture_(texture), fogAmount_(fogAmount) {}

void ParallaxLayer::draw(Vec2 camera, int viewW, int viewH, SpriteShader& shader, palette::Rgba fog) const {
    if (texture_ == nullptr || texture_->width == 0) return;
    // Whole pixels per layer so nothing shimmers (docs/FONDASI.md 7.5).
    float ox = roundPx(camera.x * row_->depthX - scroll_);
    float y = roundPx(static_cast<float>(row_->offsetY) - camera.y * row_->depthY);
    if (y > static_cast<float>(viewH) || y + static_cast<float>(texture_->height) < 0.0f) return;
    auto tw = static_cast<float>(texture_->width);
    float start = -std::fmod(ox, tw);
    if (start > 0.0f) start -= tw;
    Color tint{row_->tint.r, row_->tint.g, row_->tint.b, row_->tint.a};
    bool additive = row_->blend == BlendMode::Additive;
    if (additive) BeginBlendMode(BLEND_ADDITIVE);
    shader.apply({.mix = fogAmount_, .mixColor = fog});
    if (row_->repeatX) {
        for (float x = start; x < static_cast<float>(viewW); x += tw) DrawTexture(*texture_, static_cast<int>(x), static_cast<int>(y), tint);
    } else {
        DrawTexture(*texture_, static_cast<int>(-ox), static_cast<int>(y), tint);
    }
    shader.reset();
    if (additive) EndBlendMode();
}

Backdrop::Backdrop(const BackdropRow& row, AssetCache& assets) : row_(&row) {
    layers_.reserve(row.layers.size());
    for (const ParallaxLayerRow& l : row.layers) {
        // Depth fog: far layers sink into the area's mist (docs/ART_DIRECTION.md 6.3).
        float fog = l.depthX < 1.0f && l.blend == BlendMode::Alpha
                        ? std::pow(1.0f - l.depthX, 1.4f) * row.fogDensity
                        : 0.0f;
        layers_.emplace_back(l, layerTexture(l, assets), fog);
    }
}

void Backdrop::tick(float dt) {
    for (ParallaxLayer& l : layers_) l.tick(dt);
}

void Backdrop::drawBehind(Vec2 camera, int viewW, int viewH, SpriteShader& shader) const {
    palette::Rgba fog{row_->fogColor.r, row_->fogColor.g, row_->fogColor.b, 255};
    for (const ParallaxLayer& l : layers_)
        if (l.depth() < 1.0f) l.draw(camera, viewW, viewH, shader, fog);
}

void Backdrop::drawFront(Vec2 camera, int viewW, int viewH, SpriteShader& shader) const {
    palette::Rgba fog{row_->fogColor.r, row_->fogColor.g, row_->fogColor.b, 255};
    for (const ParallaxLayer& l : layers_)
        if (l.depth() > 1.0f) l.draw(camera, viewW, viewH, shader, fog);
}

}  // namespace ss
