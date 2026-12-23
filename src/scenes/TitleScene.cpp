#include "scenes/TitleScene.hpp"

#include "audio/AudioSystem.hpp"

#include <cmath>

#include "core/AssetCache.hpp"
#include "core/Palette.hpp"
#include "core/SceneStack.hpp"
#include "core/Settings.hpp"
#include "core/Tuning.hpp"
#include "data/ContentDb.hpp"
#include "raylib.h"
#include "scenes/SlotSelectScene.hpp"
#include "ui/Menu.hpp"
#include "ui/Text.hpp"

namespace ss {
namespace {

Color rgba(palette::Rgba c, float a = 1.0f) {
    return Color{c.r, c.g, c.b, static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * 255.0f)};
}

// A thread hanging from the top edge, swaying from its anchor.
void thread(float x, float length, float sway, Color c) {
    constexpr int kSegments = 14;
    Vector2 prev{x, -2.0f};
    for (int i = 1; i <= kSegments; ++i) {
        float t = static_cast<float>(i) / kSegments;
        Vector2 p{x + sway * t * t, -2.0f + length * t};
        DrawLineV({std::round(prev.x), std::round(prev.y)}, {std::round(p.x), std::round(p.y)}, c);
        prev = p;
    }
}

}  // namespace

TitleScene::TitleScene(SceneContext ctx, const SpriteLibrary& sprites) : Scene(ctx), sprites_(sprites) {
    if (const BackdropRow* row = ctx.content.backdrop("backdrop.gloomwood")) backdrop_ = std::make_unique<Backdrop>(*row, ctx.assets);
    shader_.load(ctx.assets);
}

void TitleScene::tick(const InputFrame& input) {
    ++ticks_;
    prevCamX_ = camX_;
    // A slow walk through the woods behind the title.
    if (!ctx_.settings.reducedMotion) camX_ += 9.0f * tuning::kDt;
    if (backdrop_) backdrop_->tick(tuning::kDt);
    // The camp's theme plays from the title through the slot screen into
    // the camp itself, so the first minutes have one unbroken piece.
    if (ctx_.audio != nullptr)
        if (const AreaRow* camp = ctx_.content.area("area.ember_camp")) ctx_.audio->setMusic(camp->musicTrack);
    if (!leaving_) {
        fade_ = std::max(0.0f, fade_ - 1.0f / 45.0f);
        if (input.confirmPressed && ticks_ > 20) {
            leaving_ = true;
            uiSound(ctx_.audio, Sfx::UiConfirm);
        }
    } else {
        fade_ = std::min(1.0f, fade_ + 1.0f / 24.0f);
        if (fade_ >= 1.0f) ctx_.scenes.replace(std::make_unique<SlotSelectScene>(ctx_, sprites_));
    }
}

void TitleScene::render(float alpha) {
    constexpr int W = tuning::kViewW;
    constexpr int H = tuning::kViewH;
    ClearBackground(rgba(palette::Ink));
    float cam = prevCamX_ + (camX_ - prevCamX_) * alpha;
    if (backdrop_) {
        shader_.begin();
        backdrop_->drawBehind({cam, 40.0f}, W, H, shader_);
        shader_.end();
    }
    // Darken toward the bottom so the prompt sits on calm ground.
    DrawRectangleGradientV(0, H / 2, W, H / 2, rgba(palette::Ink, 0.0f), rgba(palette::Ink, 0.85f));

    float t = static_cast<float>(ticks_) / 120.0f;
    float sway = ctx_.settings.reducedMotion ? 0.0f : std::sin(t * 1.3f) * 2.0f;

    // The name hangs from two crimson threads, like a puppet's crossbar.
    const char* title = "SHADOWSTRING";
    int scale = 4;
    int tw = spacedWidth(title, scale, 2);
    int tx = W / 2 - tw / 2;
    int ty = 78 + static_cast<int>(std::round(sway * 0.5f));
    thread(static_cast<float>(tx + 18), static_cast<float>(ty) + 2.0f, sway, rgba(palette::Crimson));
    thread(static_cast<float>(tx + tw - 18), static_cast<float>(ty) + 2.0f, sway, rgba(palette::Crimson));
    DrawRectangle(tx + 16, ty - 1, 5, 3, rgba(palette::CrimsonHi));
    DrawRectangle(tx + tw - 20, ty - 1, 5, 3, rgba(palette::CrimsonHi));
    drawSpaced(title, tx + 2, ty + 3, scale, 2, rgba(palette::Ink));
    drawSpaced(title, tx, ty, scale, 2, rgba(palette::Bone));

    const char* sub = "A Shadow-Puppet Metroidvania";
    int sw = textWidth(sub, 1, FontRole::Body);
    drawText(sub, W / 2 - sw / 2, ty + 48, 1, rgba(palette::Ash), FontRole::Body);
    // Control bar: a rule with a ring at each end.
    DrawRectangle(W / 2 - 70, ty + 60, 140, 1, rgba(palette::Rule));
    DrawCircleLines(W / 2 - 73, ty + 60, 2.5f, rgba(palette::Mist));
    DrawCircleLines(W / 2 + 73, ty + 60, 2.5f, rgba(palette::Mist));

    float blink = ctx_.settings.reducedMotion ? 1.0f : 0.55f + 0.45f * std::sin(t * 3.2f);
    const char* prompt = byDevice("Tekan Enter atau A untuk mulai", "Ketuk Lompat untuk mulai");
    int pw = textWidth(prompt, 1);
    drawOutlined(prompt, W / 2 - pw / 2, 196, 1, rgba(palette::Ember, blink), rgba(palette::Ink));

    const char* footer = "Proyek contoh oleh SCRIPTA Team";
    int fw = textWidth(footer, 1);
    drawText(footer, W / 2 - fw / 2, H - 16, 1, rgba(palette::Mist));
}

}  // namespace ss
