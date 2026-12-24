#include "scenes/SlotSelectScene.hpp"

#include "audio/AudioSystem.hpp"
#include "entities/Campfire.hpp"

#include <cmath>
#include <ctime>

#include "core/AssetCache.hpp"
#include "core/Palette.hpp"
#include "core/SceneStack.hpp"
#include "core/Settings.hpp"
#include "core/Tuning.hpp"
#include "data/ContentDb.hpp"
#include "factories/SpriteLibrary.hpp"
#include "raylib.h"
#include "scenes/TitleScene.hpp"
#include "scenes/WorldScene.hpp"
#include "ui/Menu.hpp"
#include "ui/Text.hpp"

namespace ss {
namespace {

constexpr int W = tuning::kViewW;
constexpr int H = tuning::kViewH;

// "Sen, 23 Des 2026 · 07.15" (docs/FONDASI.md, Indonesian formats).
std::string formatDate(std::int64_t unixSeconds) {
    static constexpr const char* kDays[] = {"Min", "Sen", "Sel", "Rab", "Kam", "Jum", "Sab"};
    static constexpr const char* kMonths[] = {"Jan", "Feb", "Mar", "Apr", "Mei", "Jun", "Jul", "Agu", "Sep", "Okt", "Nov", "Des"};
    std::time_t t = static_cast<std::time_t>(unixSeconds);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    return TextFormat("%s, %d %s %d · %02d.%02d", kDays[local.tm_wday], local.tm_mday, kMonths[local.tm_mon], local.tm_year + 1900,
                      local.tm_hour, local.tm_min);
}

// "1 j 05 mnt" or "12 mnt".
std::string formatPlayTime(int ms) {
    int minutes = ms / 60000;
    if (minutes < 60) return TextFormat("%d mnt", std::max(1, minutes));
    return TextFormat("%d j %02d mnt", minutes / 60, minutes % 60);
}

std::string placeOf(const ContentDb& db, const std::string& campfireId) {
    for (const auto& [id, room] : db.rooms())
        for (const SpawnRow& s : room.spawns)
            if (s.id == campfireId) {
                const AreaRow* area = db.area(room.row.areaId);
                return area != nullptr ? area->nameId : id;
            }
    return "Perkemahan Bara";
}

}  // namespace

SlotSelectScene::SlotSelectScene(SceneContext ctx, const SpriteLibrary& sprites) : Scene(ctx), sprites_(sprites) {
    if (const BackdropRow* row = ctx.content.backdrop("backdrop.ember_camp")) backdrop_ = std::make_unique<Backdrop>(*row, ctx.assets);
    shader_.load(ctx.assets);
    if (const AreaRow* area = ctx.content.area("area.ember_camp")) {
        // The camp's warm levels for the painted trees behind the list.
        if (const Texture2D* lut = ctx.assets.cached("lut/" + area->id)) shader_.setLut(lut);
    }
    refresh();
}

void SlotSelectScene::refresh() {
    loaded_ = ctx_.saves.ready();
    if (!loaded_) return;
    for (int i = 0; i < kSlotCount; ++i) slots_[static_cast<std::size_t>(i)] = ctx_.saves.load(i + 1);
}

void SlotSelectScene::start(int slot) {
    ctx_.session.slot = slot;
    const SaveSystem::LoadResult& r = slots_[static_cast<std::size_t>(slot - 1)];
    auto world = std::make_unique<WorldScene>(ctx_, sprites_, r.data ? &*r.data : nullptr);
    ctx_.scenes.replace(std::move(world));
}

void SlotSelectScene::tick(const InputFrame& input) {
    ++ticks_;
    prevCamX_ = camX_;
    if (!ctx_.settings.reducedMotion) camX_ += 6.0f * tuning::kDt;
    if (backdrop_) backdrop_->tick(tuning::kDt);
    if (!loaded_) refresh();
    // Fed at the in-game rate once the fire has been drawn once.
    if (firePos_.y > 0.0f && ticks_ % 2 == 0) fire_.flame(firePos_ + Vec2{0.0f, -4.0f}, fireRng_);
    fire_.tick(tuning::kDt);
    if (ctx_.audio != nullptr)
        if (const AreaRow* camp = ctx_.content.area("area.ember_camp")) ctx_.audio->setMusic(camp->musicTrack);

    if (leaving_ >= 0 || backToTitle_) {
        fade_ = std::min(1.0f, fade_ + 1.0f / 20.0f);
        if (fade_ >= 1.0f) {
            if (backToTitle_) ctx_.scenes.replace(std::make_unique<TitleScene>(ctx_, sprites_));
            else start(leaving_);
        }
        return;
    }
    fade_ = std::max(0.0f, fade_ - 1.0f / 30.0f);
    if (!loaded_ || ticks_ < 12) return;

    if (confirmDelete_) {
        if (input.leftPressed || input.rightPressed || input.upPressed || input.downPressed) {
            deleteChoice_ = 1 - deleteChoice_;
            uiSound(ctx_.audio, Sfx::UiMove);
        }
        if (input.backPressed || input.dashPressed) {
            confirmDelete_ = false;
            uiSound(ctx_.audio, Sfx::UiBack);
        }
        if (input.confirmPressed || input.attackPressed) {
            if (deleteChoice_ == 1) {
                ctx_.saves.erase(selected_ + 1);
                refresh();
                uiSound(ctx_.audio, Sfx::UiPage);
            } else {
                uiSound(ctx_.audio, Sfx::UiBack);
            }
            confirmDelete_ = false;
        }
        return;
    }
    if (input.upPressed || input.downPressed) uiSound(ctx_.audio, Sfx::UiMove);
    if (input.upPressed) selected_ = (selected_ + kSlotCount - 1) % kSlotCount;
    if (input.downPressed) selected_ = (selected_ + 1) % kSlotCount;
    if (input.deletePressed && slots_[static_cast<std::size_t>(selected_)].status != SaveSystem::Status::Empty) {
        confirmDelete_ = true;
        deleteChoice_ = 0;
        uiSound(ctx_.audio, Sfx::UiOpen);
    }
    if (input.backPressed || input.dashPressed) {
        backToTitle_ = true;
        uiSound(ctx_.audio, Sfx::UiBack);
    }
    if (input.confirmPressed || input.attackPressed) {
        // A slot that could not be read at all is not opened over; it must be cleared first.
        if (slots_[static_cast<std::size_t>(selected_)].status == SaveSystem::Status::Corrupt) {
            uiSound(ctx_.audio, Sfx::UiError);
            return;
        }
        leaving_ = selected_ + 1;
        uiSound(ctx_.audio, Sfx::UiConfirm);
    }
}

void SlotSelectScene::drawSlot(int index, int x, int y, int w, bool on, float sway) {
    const SaveSystem::LoadResult& r = slots_[static_cast<std::size_t>(index)];
    const int h = 48;
    // A hairline frame per slot; the chosen one is marked by the thread only.
    DrawRectangleLines(x - 4, y - 5, w + 8, h, ink(on ? palette::Mist : palette::Rule, on ? 0.9f : 0.6f));
    if (on) drawSelectionThread(x - 14, y + 4, sway, ink(palette::Ember));
    std::string label = TextFormat("CATATAN %d", index + 1);
    drawSpaced(label.c_str(), x, y, 1, 1, ink(on ? palette::Ember : palette::Mist), FontRole::Hud);
    if (r.status == SaveSystem::Status::Empty) {
        drawOutlined("Kosong", x, y + 13, 1, ink(on ? palette::Bone : palette::Ash), ink(palette::Ink), FontRole::Body);
        drawOutlined("Mulai perjalanan baru dari Perkemahan Bara", x, y + 26, 1, ink(palette::Mist), ink(palette::Ink), FontRole::Body);
        return;
    }
    if (r.status == SaveSystem::Status::Corrupt) {
        drawOutlined("Tidak bisa dibaca", x, y + 13, 1, ink(palette::Ember), ink(palette::Ink), FontRole::Body);
        drawOutlined(byDevice("Tekan Delete atau Y untuk mengosongkan slot ini", "Ketuk Pulih untuk mengosongkan slot ini"), x, y + 26, 1, ink(palette::Mist), ink(palette::Ink),
                     FontRole::Body);
        return;
    }
    const SaveData& d = *r.data;
    std::string place = placeOf(ctx_.content, d.lastCampfireId);
    drawOutlined(place.c_str(), x, y + 12, 1, ink(on ? palette::Bone : palette::Ash), ink(palette::Ink), FontRole::Body);
    // Right column: date and completion on the label row, Keping under them,
    // so the body line on the left keeps the full width.
    std::string pct = TextFormat("%d%%", d.completionPct);
    int pw = textWidth(pct.c_str(), 1);
    drawOutlined(pct.c_str(), x + w - pw, y + 1, 1, ink(palette::Ash), ink(palette::Ink));
    std::string date = formatDate(d.savedAt);
    int dw = textWidth(date.c_str(), 1);
    drawOutlined(date.c_str(), x + w - pw - 12 - dw, y + 1, 1, ink(palette::Mist), ink(palette::Ink));
    // Keping, with the coin drawn as a small square diamond.
    std::string shards = formatThousands(d.shards);
    int sw = textWidth(shards.c_str(), 1);
    int cx = x + w - sw - 7, cy = y + 16;
    DrawRectangle(cx, cy - 2, 3, 3, ink(palette::Coin));
    DrawRectangle(cx + 1, cy - 3, 1, 5, ink(palette::Coin));
    drawOutlined(shards.c_str(), cx + 7, y + 12, 1, ink(palette::Bone), ink(palette::Ink));
    // Powers held and time played.
    std::string powers;
    for (const SaveFlag& f : d.flags)
        if (f.kind == FlagKind::Ability)
            if (const AbilityRow* a = ctx_.content.ability(f.contentId)) powers += (powers.empty() ? "" : ", ") + a->nameId;
    std::string line = formatPlayTime(d.playTimeMs) + " · " + (powers.empty() ? std::string("belum ada kemampuan") : powers);
    drawOutlined(line.c_str(), x, y + 25, 1, ink(palette::Mist), ink(palette::Ink), FontRole::Body);
    if (r.status == SaveSystem::Status::FromBackup)
        drawOutlined(r.message.c_str(), x, y + 36, 1, ink(palette::Ember), ink(palette::Ink), FontRole::Body);
}

void SlotSelectScene::drawRestingHero(int x, int y, float alpha) {
    // The hero kneeling by a small fire, the same pose as resting in game.
    const AnimSet* hero = sprites_.find("hero");
    AssetCache& assets = ctx_.assets;
    const Texture2D* glow = proceduralTexture(assets, "procedural:glow");
    float flicker = 1.0f + (ctx_.settings.reducedMotion ? 0.0f : 0.05f * std::sin(static_cast<float>(ticks_) * 0.4f));
    BeginBlendMode(BLEND_ADDITIVE);
    float r = 70.0f * flicker;
    DrawTextureEx(*glow, {static_cast<float>(x + 26) - r, static_cast<float>(y - 8) - r}, 0.0f, 2.0f * r / static_cast<float>(glow->width),
                  ink(palette::Ember, 0.32f));
    EndBlendMode();
    if (hero != nullptr) {
        const AnimClip& rest = (*hero)[AnimId::Rest];
        if (rest.texture != nullptr && rest.frameCount > 0) {
            int frame = rest.frameCount - 1;
            Rectangle src{static_cast<float>(frame * rest.frameW), 0.0f, static_cast<float>(rest.frameW), static_cast<float>(rest.frameH)};
            Rectangle dst{static_cast<float>(x) - rest.pivot.x, static_cast<float>(y) - rest.pivot.y, static_cast<float>(rest.frameW),
                          static_cast<float>(rest.frameH)};
            shader_.begin();
            shader_.apply({.mix = 0.55f, .mixColor = palette::Ink});
            DrawTexturePro(*rest.texture, src, dst, {0, 0}, 0.0f, WHITE);
            shader_.reset();
            shader_.end();
        }
    }
    // The in-game fire: the same logs and the same flame particles.
    int fx = x + 26;
    firePos_ = {static_cast<float>(fx), static_cast<float>(y)};
    Campfire::drawLogs(fx, y);
    shader_.begin();
    fire_.draw({0.0f, 0.0f}, alpha, shader_, false);
    BeginBlendMode(BLEND_ADDITIVE);
    fire_.draw({0.0f, 0.0f}, alpha, shader_, true);
    EndBlendMode();
    shader_.end();
    DrawRectangle(x - 60, y, 140, 1, ink(palette::Ink, 0.8f));
}

void SlotSelectScene::render(float alpha) {
    ClearBackground(ink(palette::Ink));
    float cam = prevCamX_ + (camX_ - prevCamX_) * alpha;
    if (backdrop_) {
        shader_.begin();
        backdrop_->drawBehind({cam, 40.0f}, W, H, shader_);
        shader_.end();
    }
    // The left column sits on a calm, darker band.
    DrawRectangleGradientH(0, 0, W, H, ink(palette::Ink, 0.92f), ink(palette::Ink, 0.35f));
    DrawRectangleGradientV(0, H - 90, W, 90, ink(palette::Ink, 0.0f), ink(palette::Ink, 0.8f));
    drawRestingHero(392, 224, alpha);

    const int x = 40;
    drawSpaced("PILIH CATATAN", x, 26, 2, 2, ink(palette::Bone));
    drawControlBar(x + 3, 50, 150, ink(palette::Ash, 0.8f));
    drawOutlined("Tiga catatan perjalanan. Disimpan tiap kali beristirahat di perapian.", x, 58, 1, ink(palette::Mist), ink(palette::Ink),
                 FontRole::Body);

    float sway = ctx_.settings.reducedMotion ? 0.0f : std::sin(static_cast<float>(ticks_) / 120.0f * 1.6f) * 2.0f;
    if (!loaded_) {
        // Saves are still coming out of the browser's storage: skeleton slots.
        for (int i = 0; i < kSlotCount; ++i) {
            int y = 84 + i * 56;
            DrawRectangleLines(x - 4, y - 5, 288, 48, ink(palette::Rule, 0.6f));
            DrawRectangle(x, y, 60, 6, ink(palette::Rule, 0.7f));
            DrawRectangle(x, y + 14, 140, 6, ink(palette::Rule, 0.5f));
            DrawRectangle(x, y + 27, 200, 6, ink(palette::Rule, 0.4f));
        }
        drawOutlined("Membaca catatan...", x, H - 20, 1, ink(palette::Ash), ink(palette::Ink), FontRole::Body);
        return;
    }
    for (int i = 0; i < kSlotCount; ++i) drawSlot(i, x, 84 + i * 56, 280, i == selected_ && !confirmDelete_, sway);

    if (confirmDelete_) {
        int y = 84 + selected_ * 56;
        DrawRectangle(x - 4, y - 5, 289, 48, ink(palette::Ink, 0.94f));
        DrawRectangleLines(x - 4, y - 5, 289, 48, ink(palette::Ember, 0.8f));
        std::string q = TextFormat("Hapus catatan %d? Ini tidak bisa dibatalkan.", selected_ + 1);
        drawOutlined(q.c_str(), x + 4, y + 2, 1, ink(palette::Bone), ink(palette::Ink), FontRole::Body);
        const char* keep = "Simpan";
        const char* erase = "Hapus catatan";
        int ky = y + 22;
        drawOutlined(keep, x + 18, ky, 1, ink(deleteChoice_ == 0 ? palette::Bone : palette::Mist), ink(palette::Ink), FontRole::Body);
        drawOutlined(erase, x + 98, ky, 1, ink(deleteChoice_ == 1 ? palette::Ember : palette::Mist), ink(palette::Ink), FontRole::Body);
        int mark = deleteChoice_ == 0 ? x + 10 : x + 90;
        DrawCircleLines(mark, ky + 4, 2.5f, ink(palette::Ember));
        drawHints(byDevice("J pilih   K batal", "Ketuk Lompat pilih   Lesat batal"));
        return;
    }
    drawHints(byDevice("J buka   Delete hapus   K kembali", "Ketuk Lompat buka   Pulih hapus   Lesat kembali"));
}

}  // namespace ss
