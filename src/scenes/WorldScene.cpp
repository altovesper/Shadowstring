#include "scenes/WorldScene.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <ctime>
#include <string>

#include "audio/AudioSystem.hpp"
#include "core/Palette.hpp"
#include "core/SceneStack.hpp"
#include "core/Settings.hpp"
#include "data/ContentDb.hpp"
#include "entities/Boss.hpp"
#include "entities/HexerHooks.hpp"
#include "entities/Player.hpp"
#include "factories/SpriteLibrary.hpp"
#include "render/SpriteShader.hpp"
#include "world/Backdrop.hpp"
#include "raylib.h"
#include "data/SaveSystem.hpp"
#include "scenes/PauseScene.hpp"
#include "scenes/TitleScene.hpp"
#include "ui/DebugOverlay.hpp"
#include "core/Input.hpp"
#include "ui/Menu.hpp"
#include "ui/Text.hpp"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#pragma clang diagnostic ignored "-Wdollar-in-identifier-extension"
#endif

namespace ss {
namespace {

Color rgba(palette::Rgba c, float a) {
    return Color{c.r, c.g, c.b, static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * 255.0f)};
}

std::string upper(const std::string& s) {
    std::string out;
    for (char c : s) out += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return out;
}

}  // namespace

WorldScene::WorldScene(SceneContext ctx, const SpriteLibrary& sprites, const SaveData* save) : Scene(ctx), sprites_(sprites) {
    sim_ = std::make_unique<WorldSim>(WorldSim::Services{ctx.content, ctx.settings, &ctx.assets, &sprites}, ctx.settings.startRoom, save);
    hud_ = std::make_unique<Hud>(sim_->bus());
    if (ctx.audio != nullptr) audioSubs_ = ctx.audio->listen(sim_->bus());
    lastArea_ = sim_->room().row().areaId;
    // A new slot exists from the first step, so it shows on the slot screen.
    if (save == nullptr) saveNow(false);
}

void WorldScene::saveNow(bool announce) {
    if (ctx_.session.slot <= 0) return;  // developer runs never write saves
    SaveData d = sim_->snapshot();
    d.savedAt = static_cast<std::int64_t>(std::time(nullptr));
    bool ok = ctx_.saves.save(ctx_.session.slot, d);
    if (!ok) sim_->showNotice("Gagal menyimpan · penyimpanan peramban mungkin penuh atau diblokir");
    else if (announce) savedTicks_ = 0;
}

void WorldScene::quitToTitle() {
    saveNow(false);
    ctx_.scenes.pop();  // the pause overlay
    ctx_.scenes.replace(std::make_unique<TitleScene>(ctx_, sprites_));
}

void WorldScene::tick(const InputFrame& input) {
    bool pause = input.pausePressed || ctx_.session.pauseRequested;
    ctx_.session.pauseRequested = false;
    if (pause && !sim_->player().dead()) {
        ctx_.scenes.push(std::make_unique<PauseScene>(ctx_, *sim_, [this] { quitToTitle(); }));
        return;
    }
    if (input.mapPressed && !sim_->inputLocked()) {
        ctx_.scenes.push(std::make_unique<MapScene>(ctx_, *sim_));
        return;
    }
    if (input.devPressed && ctx_.settings.devTools) sim_->devEndPhase();
    if (ctx_.settings.devTools && IsKeyPressed(KEY_F7)) sim_->devWarpRight();
    if (ctx_.settings.devTools && IsKeyPressed(KEY_F8)) sim_->devToCampfire();
    sim_->tick(input);
    hud_->tick(*sim_);
    driveAudio();
    if (sim_->takeSaveRequest()) saveNow(sim_->resting());
    if (savedTicks_ >= 0 && ++savedTicks_ > 300) savedTicks_ = -1;
    // A new area name each time the hero crosses into a different area.
    const std::string& area = sim_->room().row().areaId;
    if (area != lastArea_) {
        lastArea_ = area;
        areaTitleTicks_ = 0;
    }
    ++areaTitleTicks_;
#ifdef __EMSCRIPTEN__
    // Where the hero is, for the page's scripted checks (tools/web_check.cjs).
    EM_ASM({ window.__shadowroom = UTF8ToString($0); window.__shadowslot = $1; }, sim_->room().row().id.c_str(), ctx_.session.slot);
#endif
}

std::string WorldScene::musicFor() const {
    if (const Boss* boss = sim_->boss(); boss != nullptr && !sim_->bossDefeated(boss->row().id)) {
        // The arena is quiet until the door seals; the fight's track starts
        // with the strings, and stops on the last cut so the fall is heard.
        if (boss->defeated()) return {};
        if (boss->engaged() && !boss->row().musicTrack.empty()) return boss->row().musicTrack;
        return {};
    }
    const AreaRow* area = ctx_.content.area(sim_->room().row().areaId);
    return area != nullptr ? area->musicTrack : std::string();
}

void WorldScene::driveAudio() {
    AudioSystem* audio = ctx_.audio;
    if (audio == nullptr) return;
    audio->setMusic(musicFor());
    Vec2 cam = sim_->camera().view(1.0f);
    audio->setListener(cam + Vec2{240.0f, 135.0f});
    // Music ducks while a string cut holds the world still and through the
    // slow fall of the boss.
    bool cut = sim_->hitStop().remaining() >= 12 && sim_->boss() != nullptr;
    audio->setDuck(sim_->slowMotion() ? 0.35f : cut ? 0.45f : 1.0f);
    // The nearest fire crackles louder as the hero walks up to it.
    float level = 0.0f;
    for (const auto& e : sim_->room().entities()) {
        if (e->kind() != Entity::Kind::Campfire) continue;
        Vec2 d = e->position() - sim_->player().position();
        float dist = std::sqrt(d.x * d.x + d.y * d.y);
        float near = std::clamp(1.0f - (dist - 24.0f) / 260.0f, 0.0f, 1.0f);
        level = std::max(level, near * near * (sim_->resting() ? 0.85f : 0.6f));
    }
    audio->setAmbient(level);
}

void WorldScene::render(float alpha) {
    lastAlpha_ = alpha;
    sim_->render(alpha);
    hud_->draw(*sim_, ctx_.settings);
    drawPrompt();
    drawNotice();
    drawBossIntro();
    drawRewardCard();

    // Area name on arrival in Cinzel capitals: holds, then fades.
    constexpr int kIn = 40, kHold = 200, kOut = 70;
    int t = areaTitleTicks_;
    // Hidden under the pause menu and the map, which carry their own titles.
    if (t < kIn + kHold + kOut && !sim_->room().row().isArena && ctx_.scenes.top() == this) {
        float a = t < kIn ? static_cast<float>(t) / kIn : t < kIn + kHold ? 1.0f : 1.0f - static_cast<float>(t - kIn - kHold) / kOut;
        const AreaRow* area = ctx_.content.area(sim_->room().row().areaId);
        std::string caps = upper(area != nullptr ? area->nameId : std::string());
        const char* name = caps.c_str();
        auto ac = static_cast<unsigned char>(a * 255.0f);
        int w = spacedWidth(name, 2, 3);
        int x = 240 - w / 2;
        int y = 64;
        drawSpaced(name, x + 1, y + 2, 2, 3, Color{palette::Ink.r, palette::Ink.g, palette::Ink.b, ac});
        drawSpaced(name, x, y, 2, 3, Color{palette::Bone.r, palette::Bone.g, palette::Bone.b, ac});
        // The control bar: a 1 px rule with a ring at each end (docs/ART_DIRECTION.md 4.1).
        Color rule{palette::Ash.r, palette::Ash.g, palette::Ash.b, static_cast<unsigned char>(a * 200.0f)};
        int rw = std::max(w, 120);
        DrawRectangle(240 - rw / 2, y + 26, rw, 1, rule);
        DrawCircleLines(240 - rw / 2 - 3, y + 26, 2.5f, rule);
        DrawCircleLines(240 + rw / 2 + 3, y + 26, 2.5f, rule);
        std::string subCaps = upper(area != nullptr ? area->nameEn : std::string());
        const char* sub = subCaps.c_str();
        int sw = textWidth(sub, 1);
        drawOutlined(sub, 240 - sw / 2, y + 32, 1, Color{palette::Ash.r, palette::Ash.g, palette::Ash.b, ac},
                     Color{palette::Ink.r, palette::Ink.g, palette::Ink.b, ac});
    }
}


// The kelir: a lit screen with a puppet's shadow cast on it, the frame the
// game uses for its big moments (boss names, new abilities).
void WorldScene::drawKelir(int x, int y, float alpha, const AnimClip* figure, int frame, bool flip, int strings) {
    AssetCache* assets = sim_->assets();
    if (assets == nullptr) return;
    const Texture2D* kelir = proceduralTexture(*assets, "procedural:kelir");
    int w = kelir->width, h = kelir->height;
    // The wooden frame: ink with a bone hairline inside.
    DrawRectangle(x - 3, y - 3, w + 6, h + 6, rgba(palette::Ink, alpha));
    DrawTexture(*kelir, x, y, Color{255, 255, 255, static_cast<unsigned char>(alpha * 255.0f)});
    DrawRectangleLines(x - 2, y - 2, w + 4, h + 4, rgba(palette::BoneShade, alpha * 0.6f));
    if (figure == nullptr || figure->texture == nullptr) return;
    // The puppet's shadow, feet on the bottom rail, and the rods (here, the
    // crimson strings) that hold it.
    Vec2 feet{static_cast<float>(x + w / 2), static_cast<float>(y + h - 6)};
    Rectangle src{static_cast<float>(frame * figure->frameW), 0.0f, static_cast<float>(flip ? -figure->frameW : figure->frameW),
                  static_cast<float>(figure->frameH)};
    float pivotX = flip ? static_cast<float>(figure->frameW) - figure->pivot.x : figure->pivot.x;
    Rectangle dst{feet.x - pivotX, feet.y - figure->pivot.y, static_cast<float>(figure->frameW), static_cast<float>(figure->frameH)};
    SpriteShader& shader = sim_->shader();
    shader.begin();
    shader.apply({.mix = 1.0f, .mixColor = palette::withAlpha(palette::Ink, 255)});
    // A soft second shadow, the way a puppet held off the screen blurs.
    DrawTexturePro(*figure->texture, src, {dst.x + 3.0f, dst.y, dst.width, dst.height}, {0, 0}, 0.0f,
                   Color{255, 255, 255, static_cast<unsigned char>(alpha * 70.0f)});
    DrawTexturePro(*figure->texture, src, dst, {0, 0}, 0.0f, Color{255, 255, 255, static_cast<unsigned char>(alpha * 245.0f)});
    shader.reset();
    shader.end();
    // The strings end where they do in the fight: the Penenung's own hook
    // table for this idle frame (back, hood, hand), mirrored with the art.
    const auto& hooks = hexer_hooks::kTable[0][static_cast<std::size_t>(std::clamp(frame, 0, hexer_hooks::kMaxFrames - 1))];
    for (int i = 0; i < std::min(strings, 3); ++i) {
        // Mirrored art puts the hand on the left: keep the strings from crossing.
        const hexer_hooks::Point& p = hooks[static_cast<std::size_t>(flip ? 2 - i : i)];
        float hx = feet.x + (flip ? -p.x : p.x);
        float hy = feet.y + p.y;
        float top = feet.x + static_cast<float>(i - 1) * 22.0f;
        DrawLineV({top, static_cast<float>(y)}, {hx, hy}, rgba(palette::Crimson, alpha * 0.9f));
        DrawRectangle(static_cast<int>(std::round(hx)) - 1, static_cast<int>(std::round(hy)) - 1, 3, 3, rgba(palette::Crimson, alpha));
    }
}

void WorldScene::drawBossIntro() {
    const Boss* boss = sim_->boss();
    if (boss == nullptr || !boss->inIntro()) return;
    // Letterbox bars while the puppet is lowered, then the name card.
    int t = boss->stateTicks();
    int len = boss->introTicks();
    float bars = std::min({1.0f, static_cast<float>(t) / 20.0f, static_cast<float>(len - t) / 20.0f});
    int barH = static_cast<int>(std::round(std::clamp(bars, 0.0f, 1.0f) * 18.0f));
    DrawRectangle(0, 0, 480, barH, rgba(palette::Ink, 1.0f));
    DrawRectangle(0, 270 - barH, 480, barH, rgba(palette::Ink, 1.0f));
    t -= boss->lowerTicks() + 10;
    len -= boss->lowerTicks() + 10;
    if (t < 0) return;
    float a = std::min({1.0f, static_cast<float>(t) / 24.0f, static_cast<float>(len - t) / 30.0f});
    a = std::clamp(a, 0.0f, 1.0f);
    DrawRectangle(0, barH, 480, 270 - 2 * barH, rgba(palette::Ink, a * 0.6f));
    const AnimSet* set = sprites_.find(boss->row().spriteSet);
    const AnimClip* idle = set != nullptr ? &(*set)[AnimId::Idle] : nullptr;
    int frame = idle != nullptr && idle->frameCount > 0 ? (t / 15) % idle->frameCount : 0;
    // The card slides up a few pixels as it appears.
    int lift = static_cast<int>((1.0f - a) * 6.0f);
    int kx = 90, ky = 34 + lift;
    drawKelir(kx, ky, a, idle, frame, true, 3);
    std::string name = upper(boss->row().nameId);
    int ny = ky + 132 + 14;
    int nw = spacedWidth(name.c_str(), 2, 3);
    drawSpaced(name.c_str(), 240 - nw / 2 + 1, ny + 1, 2, 3, rgba(palette::Ink, a));
    drawSpaced(name.c_str(), 240 - nw / 2, ny, 2, 3, rgba(palette::Bone, a));
    int ry = ny + textHeight(2, FontRole::Display) + 6;
    DrawRectangle(240 - 60, ry, 120, 1, rgba(palette::Ash, a * 0.7f));
    const std::string& title = boss->row().titleId;
    int tw = textWidth(title.c_str(), 1, FontRole::Body);
    drawOutlined(title.c_str(), 240 - tw / 2, ry + 6, 1, rgba(palette::Ash, a), rgba(palette::Ink, a), FontRole::Body);
}

void WorldScene::drawRewardCard() {
    int t = sim_->rewardCardTicks();
    if (t < 0) return;
    float a = std::clamp(static_cast<float>(t) / 24.0f, 0.0f, 1.0f);
    DrawRectangle(0, 0, 480, 270, rgba(palette::Ink, a * 0.55f));
    const AnimSet* hero = sprites_.find("hero");
    const AbilityRow* ability = ctx_.content.ability(sim_->lastRewardAbility());
    // A boss that gives no power ends on its story card: the hero at rest
    // under the cut thread instead of the new move.
    const AnimClip* dash = hero != nullptr ? &(*hero)[ability != nullptr ? AnimId::Dash : AnimId::Idle] : nullptr;
    int frame = dash != nullptr && dash->frameCount > 0 ? (t / 6) % dash->frameCount : 0;
    int kx = 90, ky = 30;
    drawKelir(kx, ky, a, dash, frame, false, 0);
    const char* eyebrow = ability != nullptr ? "KEMAMPUAN BARU" : "BENANG PERTAMA PUTUS";
    int ew = spacedWidth(eyebrow, 1, 1, FontRole::Hud);
    drawSpaced(eyebrow, 240 - ew / 2, ky + 132 + 10, 1, 1, rgba(palette::Ember, a), FontRole::Hud);
    std::string upperName = upper(ability != nullptr ? ability->nameId : std::string("Sang Penenung jatuh"));
    const char* name = upperName.c_str();
    int nw = spacedWidth(name, 2, 4);
    int ny = ky + 132 + 24;
    drawSpaced(name, 240 - nw / 2 + 1, ny + 1, 2, 4, rgba(palette::Ink, a));
    drawSpaced(name, 240 - nw / 2, ny, 2, 4, rgba(palette::Bone, a));
    const char* body = ability != nullptr ? ability->hintId.c_str()
                                          : "Dua benang lagi menjulur ke Menara Dalang. Keping hadiah sudah di kantongmu.";
    int bw = textWidth(body, 1, FontRole::Body);
    drawOutlined(body, 240 - bw / 2, ny + textHeight(2, FontRole::Display) + 8, 1, rgba(palette::Ash, a), rgba(palette::Ink, a),
                 FontRole::Body);
    if (t > 90) {
        const char* go = byDevice("J  lanjut", "Ketuk Lompat  lanjut");
        int gw = textWidth(go, 1);
        drawOutlined(go, 480 - 12 - gw, 270 - 16, 1, rgba(palette::Mist, a), rgba(palette::Ink, a));
    }
}

void WorldScene::drawPrompt() {
    // What the hero can do here, over the spot: an Up glyph and a verb, or a
    // plain sentence for a way that is closed. Set in the pixel face: it is
    // a key hint, and the book face loses its thin strokes at this size.
    const auto& prompt = sim_->prompt();
    if (!prompt || sim_->inputLocked()) return;
    Vec2 cam = sim_->camera().view(lastAlpha_);
    int cx = static_cast<int>(std::round(prompt->at.x - cam.x));
    int cy = static_cast<int>(std::round(prompt->at.y - cam.y));
    const std::string& text = prompt->text;
    // On touch screens the keycap is the on-screen Up button: "Ketuk [^] Istirahat".
    const char* tap = prompt->up && touchUi() ? "Ketuk" : "";
    int tapW = *tap != 0 ? textWidth(tap, 1, FontRole::Hud) + 4 : 0;
    int w = tapW + textWidth(text.c_str(), 1, FontRole::Hud) + (prompt->up ? 14 : 0);
    int x = std::clamp(cx - w / 2, 6, 480 - 6 - w);
    int y = std::clamp(cy, 22, 230);
    if (tapW > 0) {
        drawOutlined(tap, x, y, 1, rgba(palette::Ash, 1.0f), rgba(palette::Ink, 1.0f), FontRole::Hud);
        x += tapW;
    }
    if (prompt->up) {
        // The Up key as a small sharp-cornered keycap with a triangle.
        DrawRectangle(x - 1, y - 2, 11, 11, rgba(palette::Ink, 0.85f));
        DrawRectangleLines(x - 1, y - 2, 11, 11, rgba(palette::Bone, 0.9f));
        DrawTriangle({static_cast<float>(x) + 4.5f, static_cast<float>(y)}, {static_cast<float>(x + 1), static_cast<float>(y + 6)},
                     {static_cast<float>(x + 8), static_cast<float>(y + 6)}, rgba(palette::Bone, 1.0f));
        x += 14;
    }
    drawOutlined(text.c_str(), x, y, 1, rgba(prompt->up ? palette::Bone : palette::Ash, 1.0f), rgba(palette::Ink, 1.0f), FontRole::Hud);
}

void WorldScene::drawNotice() {
    // Quiet lines bottom left: what was found, and that the game was saved.
    int y = 270 - 18;
    if (savedTicks_ >= 0) {
        float a = std::min({1.0f, static_cast<float>(savedTicks_) / 20.0f, static_cast<float>(300 - savedTicks_) / 40.0f});
        const AreaRow* area = ctx_.content.area(sim_->room().row().areaId);
        std::string line = std::string("Disimpan · ") + (area != nullptr ? area->nameId : "");
        drawOutlined(line.c_str(), 12, y, 1, rgba(palette::Ash, a), rgba(palette::Ink, a), FontRole::Body);
        y -= 13;
    }
    const auto& n = sim_->notice();
    if (n.ticks >= 0) {
        float a = std::min({1.0f, static_cast<float>(n.ticks) / 16.0f, static_cast<float>(260 - n.ticks) / 40.0f});
        drawOutlined(n.text.c_str(), 12, y, 1, rgba(palette::Bone, a), rgba(palette::Ink, a), FontRole::Body);
    }
}

void WorldScene::renderScreen(const Viewport& vp) {
    if (!ctx_.settings.debugOverlay) return;
    sim_->drawDebug(vp, lastAlpha_);
    drawDebugPanel(*sim_, vp, ctx_.settings);
}

}  // namespace ss
