#include "scenes/WorldScene.hpp"

#include "core/Palette.hpp"
#include "core/SceneStack.hpp"
#include "core/Settings.hpp"
#include "data/ContentDb.hpp"
#include "entities/Player.hpp"
#include "raylib.h"
#include "scenes/TitleScene.hpp"
#include "ui/DebugOverlay.hpp"
#include "ui/Text.hpp"

namespace ss {

WorldScene::WorldScene(SceneContext ctx, const SpriteLibrary& sprites) : Scene(ctx), sprites_(sprites) {
    sim_ = std::make_unique<WorldSim>(WorldSim::Services{ctx.content, ctx.settings, &ctx.assets, &sprites}, "room.wood_01");
    hud_ = std::make_unique<Hud>(sim_->bus());
}

void WorldScene::tick(const InputFrame& input) {
    if (input.backPressed) {
        ctx_.scenes.replace(std::make_unique<TitleScene>(ctx_, sprites_));
        return;
    }
    sim_->tick(input);
    hud_->tick(*sim_);
    ++areaTitleTicks_;
}

void WorldScene::render(float alpha) {
    lastAlpha_ = alpha;
    sim_->render(alpha);
    hud_->draw(*sim_, ctx_.settings);

    // Area name on arrival: holds, then fades (Cinzel later; pixel font for now).
    constexpr int kIn = 40, kHold = 200, kOut = 70;
    int t = areaTitleTicks_;
    if (t < kIn + kHold + kOut) {
        float a = t < kIn ? static_cast<float>(t) / kIn : t < kIn + kHold ? 1.0f : 1.0f - static_cast<float>(t - kIn - kHold) / kOut;
        const AreaRow* area = ctx_.content.area(sim_->room().row().areaId);
        const char* name = area != nullptr ? area->nameId.c_str() : "";
        auto ac = static_cast<unsigned char>(a * 255.0f);
        int w = textWidth(name, 2);
        int x = 240 - w / 2;
        int y = 64;
        drawOutlined(name, x, y, 2, Color{palette::Bone.r, palette::Bone.g, palette::Bone.b, ac},
                     Color{palette::Ink.r, palette::Ink.g, palette::Ink.b, ac});
        // The control bar: a 1 px rule with a ring at each end (docs/ART_DIRECTION.md 4.1).
        Color rule{palette::Ash.r, palette::Ash.g, palette::Ash.b, static_cast<unsigned char>(a * 200.0f)};
        int rw = std::max(w, 120);
        DrawRectangle(240 - rw / 2, y + 26, rw, 1, rule);
        DrawCircleLines(240 - rw / 2 - 3, y + 26, 2.5f, rule);
        DrawCircleLines(240 + rw / 2 + 3, y + 26, 2.5f, rule);
        const char* sub = area != nullptr ? area->nameEn.c_str() : "";
        int sw = textWidth(sub, 1);
        drawOutlined(sub, 240 - sw / 2, y + 32, 1, Color{palette::Ash.r, palette::Ash.g, palette::Ash.b, ac},
                     Color{palette::Ink.r, palette::Ink.g, palette::Ink.b, ac});
    }
}

void WorldScene::renderScreen(const Viewport& vp) {
    if (!ctx_.settings.debugOverlay) return;
    sim_->drawDebug(vp, lastAlpha_);
    drawDebugPanel(*sim_, vp, ctx_.settings);
}

}  // namespace ss
