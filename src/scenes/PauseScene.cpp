#include "scenes/PauseScene.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "audio/AudioSystem.hpp"
#include "core/Palette.hpp"
#include "core/SceneStack.hpp"
#include "core/Settings.hpp"
#include "core/Tuning.hpp"
#include "data/ContentDb.hpp"
#include "data/SaveSystem.hpp"
#include "entities/Player.hpp"
#include "raylib.h"
#include "ui/Menu.hpp"
#include "ui/Text.hpp"
#include "world/WorldSim.hpp"

namespace ss {
namespace {

constexpr int W = tuning::kViewW;
constexpr int H = tuning::kViewH;

std::string percent(float v) { return TextFormat("%d%%", static_cast<int>(std::lround(v * 100.0f))); }

}  // namespace

PauseScene::PauseScene(SceneContext ctx, const WorldSim& sim, std::function<void()> quitToTitle)
    : Scene(ctx), sim_(sim), quitToTitle_(std::move(quitToTitle)) {}

std::vector<MenuItem> PauseScene::items() const {
    const Settings& s = ctx_.settings;
    switch (page_) {
        case Page::Main:
            return {{"Lanjutkan", ""}, {"Peta", ""}, {"Pengaturan", ""}, {"Keluar ke judul", ""}};
        case Page::Settings:
            return {{"Gerak dikurangi", s.reducedMotion ? "Nyala" : "Mati"},
                    {"Guncangan layar", percent(s.shakeScale)},
                    {"Volume utama", percent(s.masterVolume)},
                    {"Musik", percent(s.musicVolume)},
                    {"Efek suara", percent(s.sfxVolume)},
                    {"Kembali", ""}};
        case Page::ConfirmQuit:
            return {{"Tetap bermain", ""}, {"Keluar ke judul", ""}};
    }
    return {};
}

void PauseScene::saveSettings() { ctx_.saves.storage().write(kSettingsFile, encodeSettings(ctx_.settings)), ctx_.saves.storage().flush(); }

void PauseScene::tick(const InputFrame& input) {
    ++ticks_;
    if (ticks_ == 1) uiSound(ctx_.audio, Sfx::UiOpen);
    std::vector<MenuItem> list = items();
    if (input.upPressed || input.downPressed) uiSound(ctx_.audio, Sfx::UiMove);
    if (input.upPressed) selected_ = stepSelection(list, selected_, -1);
    if (input.downPressed) selected_ = stepSelection(list, selected_, 1);
    bool confirm = input.confirmPressed || input.attackPressed;
    bool back = input.backPressed || input.dashPressed;

    if (page_ == Page::Main) {
        if ((input.pausePressed || back) && ticks_ > 2) {
            uiSound(ctx_.audio, Sfx::UiClose);
            ctx_.scenes.pop();
            return;
        }
        if (!confirm) return;
        if (selected_ == 0) uiSound(ctx_.audio, Sfx::UiClose), ctx_.scenes.pop();
        if (selected_ == 1) ctx_.scenes.push(std::make_unique<MapScene>(ctx_, sim_));
        if (selected_ == 2) uiSound(ctx_.audio, Sfx::UiConfirm), page_ = Page::Settings, selected_ = 0;
        if (selected_ == 3) uiSound(ctx_.audio, Sfx::UiConfirm), page_ = Page::ConfirmQuit, selected_ = 0;
        return;
    }
    if (page_ == Page::ConfirmQuit) {
        if (back) uiSound(ctx_.audio, Sfx::UiBack), page_ = Page::Main, selected_ = 3;
        if (confirm && selected_ == 0) uiSound(ctx_.audio, Sfx::UiBack), page_ = Page::Main, selected_ = 0;
        else if (confirm && selected_ == 1) uiSound(ctx_.audio, Sfx::UiConfirm), quitToTitle_();
        return;
    }
    // Settings: left and right change a value, confirm toggles or steps it.
    Settings& s = ctx_.settings;
    int dir = input.leftPressed ? -1 : (input.rightPressed || confirm) ? 1 : 0;
    if (selected_ == 0 && dir != 0) s.reducedMotion = !s.reducedMotion;
    if (selected_ == 1 && dir != 0) {
        // 0, 50 or 100%: three steps are enough to feel the difference.
        int step = static_cast<int>(std::lround(s.shakeScale * 2.0f));
        step = std::clamp(step + dir, 0, 2);
        s.shakeScale = static_cast<float>(step) * 0.5f;
    }
    auto stepLevel = [dir](float& v) { v = std::clamp(std::round((v + 0.1f * static_cast<float>(dir)) * 10.0f) / 10.0f, 0.0f, 1.0f); };
    if (selected_ == 2 && dir != 0) stepLevel(s.masterVolume);
    if (selected_ == 3 && dir != 0) stepLevel(s.musicVolume);
    if (selected_ == 4 && dir != 0) stepLevel(s.sfxVolume);
    // The effects level is heard at once: a tick at the new level.
    if (selected_ <= 4 && dir != 0) uiSound(ctx_.audio, Sfx::UiMove);
    if ((selected_ == 5 && confirm) || back) {
        uiSound(ctx_.audio, Sfx::UiBack);
        saveSettings();
        page_ = Page::Main;
        selected_ = 2;
    }
}

void PauseScene::render(float) {
    // The world stays visible underneath, dimmed to 70% ink.
    DrawRectangle(0, 0, W, H, ink(palette::Ink, 0.7f));
    float sway = ctx_.settings.reducedMotion ? 0.0f : std::sin(static_cast<float>(ticks_) / 120.0f * 1.6f) * 2.0f;
    const int x = 56;
    const char* title = page_ == Page::Settings ? "PENGATURAN" : page_ == Page::ConfirmQuit ? "KELUAR?" : "JEDA";
    drawSpaced(title, x, 40, 2, 3, ink(palette::Bone));
    drawControlBar(x + 3, 64, 140, ink(palette::Ash, 0.8f));
    std::vector<MenuItem> list = items();
    drawMenuList(list, selected_, x, 82, 200, sway);

    // Right column: where the hero is and what they carry, in plain words.
    const AreaRow* area = ctx_.content.area(sim_.room().row().areaId);
    int rx = 300;
    drawSpaced("SEKARANG", rx, 84, 1, 1, ink(palette::Ember), FontRole::Hud);
    drawOutlined(area != nullptr ? area->nameId.c_str() : "", rx, 98, 1, ink(palette::Bone), ink(palette::Ink), FontRole::Body);
    std::string shards = std::string(formatThousands(sim_.player().shards())) + " Keping";
    drawOutlined(shards.c_str(), rx, 112, 1, ink(palette::Ash), ink(palette::Ink), FontRole::Body);
    std::string deaths = TextFormat("%d kali jatuh", sim_.deaths());
    drawOutlined(deaths.c_str(), rx, 126, 1, ink(palette::Mist), ink(palette::Ink), FontRole::Body);

    if (page_ == Page::Settings) {
        const char* note = selected_ == 4   ? "Tebasan, langkah, pintu, dan bunyi menu."
                           : selected_ == 3 ? "Lagu perkemahan, hutan, dan pertarungan."
                           : selected_ == 2 ? "Semua suara sekaligus. Disimpan di perangkat ini."
                           : selected_ == 1 ? "Guncangan saat terkena dan saat bos berganti babak."
                           : selected_ == 0 ? "Mematikan kilatan, ayunan dan guncangan layar."
                                            : "";
        drawOutlined(note, x, 82 + 6 * 18 + 10, 1, ink(palette::Mist), ink(palette::Ink), FontRole::Body);
        drawHints(byDevice("Kiri Kanan ubah   K kembali", "Ketuk kiri kanan ubah   Lesat kembali"));
    } else if (page_ == Page::ConfirmQuit) {
        const char* note = ctx_.session.slot > 0 ? "Perjalanan disimpan di perapian terakhir." : "Mode uji: tidak ada yang disimpan.";
        drawOutlined(note, x, 82 + 2 * 18 + 10, 1, ink(palette::Mist), ink(palette::Ink), FontRole::Body);
        drawHints(byDevice("J pilih   K kembali", "Ketuk Lompat pilih   Lesat kembali"));
    } else {
        drawHints(byDevice("J pilih   Esc lanjut", "Ketuk Lompat pilih   Jeda lanjut"));
    }
}

MapScene::MapScene(SceneContext ctx, const WorldSim& sim) : Scene(ctx), sim_(sim) {}

void MapScene::tick(const InputFrame& input) {
    ++ticks_;
    if (ticks_ == 1) uiSound(ctx_.audio, Sfx::UiPage);
    if (ticks_ > 2 && (input.mapPressed || input.backPressed || input.pausePressed || input.dashPressed || input.confirmPressed)) {
        uiSound(ctx_.audio, Sfx::UiClose);
        ctx_.scenes.pop();
    }
}

void MapScene::render(float) {
    DrawRectangle(0, 0, W, H, ink(palette::Ink, 0.9f));
    const ContentDb& db = ctx_.content;
    const SaveData& p = sim_.progress();
    auto known = [&](const std::string& id) { return p.has(FlagKind::RoomVisited, id) || p.has(FlagKind::RoomMapped, id); };

    // Fit every built room (seen or not) so the frame does not jump as rooms appear.
    int minX = std::numeric_limits<int>::max(), minY = minX, maxX = std::numeric_limits<int>::min(), maxY = maxX;
    for (const auto& [id, room] : db.rooms()) {
        minX = std::min(minX, room.row.mapX);
        minY = std::min(minY, room.row.mapY);
        maxX = std::max(maxX, room.row.mapX + room.row.widthTiles);
        maxY = std::max(maxY, room.row.mapY + room.row.heightTiles);
    }
    const Rectangle frame{24.0f, 58.0f, 432.0f, 150.0f};
    float s = std::min(frame.width / static_cast<float>(maxX - minX), frame.height / static_cast<float>(maxY - minY));
    float ox = frame.x + (frame.width - static_cast<float>(maxX - minX) * s) * 0.5f;
    float oy = frame.y + (frame.height - static_cast<float>(maxY - minY) * s) * 0.5f;
    auto mapRect = [&](const RoomRow& r) {
        return Rectangle{std::round(ox + static_cast<float>(r.mapX - minX) * s), std::round(oy + static_cast<float>(r.mapY - minY) * s),
                         std::round(static_cast<float>(r.widthTiles) * s), std::round(static_cast<float>(r.heightTiles) * s)};
    };

    const AreaRow* here = db.area(sim_.room().row().areaId);
    drawSpaced("PETA", 24, 22, 2, 3, ink(palette::Bone));
    drawControlBar(27, 46, 90, ink(palette::Ash, 0.8f));
    std::string where = here != nullptr ? here->nameId : "";
    drawOutlined(where.c_str(), 132, 28, 1, ink(palette::Ash), ink(palette::Ink), FontRole::Body);
    if (!p.has(FlagKind::RoomMapped, "room.wood_01")) {
        drawOutlined("Hanya ruang yang sudah didatangi. Peta dijual di perkemahan.", 132, 40, 1, ink(palette::Mist),
                     ink(palette::Ink), FontRole::Body);
    }

    float pulse = ctx_.settings.reducedMotion ? 1.0f : 0.6f + 0.4f * std::sin(static_cast<float>(ticks_) * 0.12f);
    for (const auto& [id, room] : db.rooms()) {
        if (!known(id)) continue;
        Rectangle r = mapRect(room.row);
        bool visited = p.has(FlagKind::RoomVisited, id);
        bool current = id == sim_.roomId();
        const AreaRow* area = db.area(room.row.areaId);
        // Open air in moonlit grey for the forest, ember brown for the camp;
        // rooms only bought on a map stay fainter until walked.
        Color fill = ink(palette::Mist, visited ? 0.42f : 0.2f);
        if (area != nullptr && area->isHub) fill = Color{0x8A, 0x52, 0x34, static_cast<unsigned char>(visited ? 200 : 90)};
        // The room's own shape: its open air filled row by row from the
        // tile grid, so pillars, pits and ledges show at map scale.
        DrawRectangleRec(r, ink(palette::Ink, 0.6f));
        for (std::size_t ty = 0; ty < room.tiles.size(); ++ty) {
            const std::string& line = room.tiles[ty];
            std::size_t tx = 0;
            while (tx < line.size()) {
                if (solidTile(line[tx])) {
                    ++tx;
                    continue;
                }
                std::size_t end = tx;
                while (end < line.size() && !solidTile(line[end])) ++end;
                float x0 = std::round(r.x + static_cast<float>(tx) * s), x1 = std::round(r.x + static_cast<float>(end) * s);
                float y0 = std::round(r.y + static_cast<float>(ty) * s), y1 = std::round(r.y + static_cast<float>(ty + 1) * s);
                if (x1 > x0 && y1 > y0) DrawRectangleRec({x0, y0, x1 - x0, y1 - y0}, fill);
                tx = end;
            }
        }
        DrawRectangleLinesEx(r, 1.0f, current ? ink(palette::Bone) : ink(palette::Mist, visited ? 0.55f : 0.25f));
        // Doors: short bright ticks across the edge where a link opens.
        for (const RoomLinkRow& l : room.links) {
            float a = static_cast<float>(l.spanFrom) * s, b = static_cast<float>(l.spanTo) * s;
            Color door = l.sealed ? ink(palette::Crimson) : ink(palette::Ink);
            if (l.edge == LinkEdge::Left) DrawRectangle(static_cast<int>(r.x), static_cast<int>(r.y + a), 1, std::max(2, static_cast<int>(b - a)), door);
            if (l.edge == LinkEdge::Right)
                DrawRectangle(static_cast<int>(r.x + r.width - 1), static_cast<int>(r.y + a), 1, std::max(2, static_cast<int>(b - a)), door);
            if (l.edge == LinkEdge::Bottom || l.edge == LinkEdge::Door) {
                int yy = l.edge == LinkEdge::Bottom ? static_cast<int>(r.y + r.height - 1) : static_cast<int>(r.y + r.height * 0.5f);
                DrawRectangle(static_cast<int>(r.x + a), yy, std::max(2, static_cast<int>(b - a)), l.edge == LinkEdge::Door ? 3 : 1, door);
            }
        }
        for (const SpawnRow& sp : room.spawns) {
            if (sp.kind != SpawnKind::Campfire) continue;
            int fx = static_cast<int>(r.x + sp.x / 16.0f * s), fy = static_cast<int>(r.y + sp.y / 16.0f * s);
            DrawTriangle({static_cast<float>(fx), static_cast<float>(fy - 6)}, {static_cast<float>(fx - 3), static_cast<float>(fy)},
                         {static_cast<float>(fx + 3), static_cast<float>(fy)}, ink(palette::Ember));
        }
    }
    // A boss still alive: its arena hangs from a crimson thread.
    for (const auto& [id, boss] : db.bosses()) {
        const RoomData* arena = db.room(boss.arenaRoomId);
        if (arena == nullptr || !known(boss.arenaRoomId)) continue;
        Rectangle r = mapRect(arena->row);
        int cx = static_cast<int>(r.x + r.width * 0.5f);
        if (!sim_.bossDefeated(id)) {
            DrawLine(cx, static_cast<int>(frame.y - 8), cx, static_cast<int>(r.y + r.height * 0.5f) - 3, ink(palette::Crimson));
            DrawCircleLines(cx, static_cast<int>(r.y + r.height * 0.5f), 3.0f, ink(palette::CrimsonHi));
        } else {
            DrawCircleLines(cx, static_cast<int>(r.y + r.height * 0.5f), 3.0f, ink(palette::Mist));
            DrawLine(cx - 3, static_cast<int>(r.y + r.height * 0.5f) + 3, cx + 3, static_cast<int>(r.y + r.height * 0.5f) - 3, ink(palette::Mist));
        }
    }
    // The Bayang, if one waits somewhere.
    if (const auto& shade = sim_.shade(); shade && known(shade->roomId)) {
        if (const RoomData* room = db.room(shade->roomId)) {
            Rectangle r = mapRect(room->row);
            int sx = static_cast<int>(r.x + shade->at.x / 16.0f * s), sy = static_cast<int>(r.y + shade->at.y / 16.0f * s);
            DrawRectangle(sx - 1, sy - 4, 3, 4, ink(palette::Mist));
        }
    }
    // The hero: a bone square with a ring, pulsing gently.
    {
        Rectangle r = mapRect(sim_.room().row());
        Vec2 at = sim_.player().position();
        int hx = static_cast<int>(r.x + at.x / 16.0f * s), hy = static_cast<int>(r.y + (at.y - 12.0f) / 16.0f * s);
        DrawRectangle(hx - 1, hy - 1, 3, 3, ink(palette::Bone));
        DrawCircleLines(hx, hy, 4.0f + pulse, ink(palette::Bone, 0.6f));
    }

    // Legend, left to right, plain words beside each glyph.
    int ly = 222, lx = 24;
    auto entry = [&](const char* label, auto glyph) {
        glyph(lx, ly);
        drawOutlined(label, lx + 10, ly - 4, 1, ink(palette::Ash), ink(palette::Ink), FontRole::Hud);
        lx += 16 + textWidth(label, 1, FontRole::Hud) + 14;
    };
    entry("Kamu", [&](int x, int y) {
        DrawRectangle(x, y - 1, 3, 3, ink(palette::Bone));
        DrawCircleLines(x + 1, y, 4.0f, ink(palette::Bone, 0.6f));
    });
    entry("Perapian", [&](int x, int y) {
        DrawTriangle({static_cast<float>(x + 1), static_cast<float>(y - 5)}, {static_cast<float>(x - 2), static_cast<float>(y + 2)},
                     {static_cast<float>(x + 4), static_cast<float>(y + 2)}, ink(palette::Ember));
    });
    entry("Dalang", [&](int x, int y) {
        DrawLine(x + 1, y - 7, x + 1, y - 3, ink(palette::Crimson));
        DrawCircleLines(x + 1, y, 3.0f, ink(palette::CrimsonHi));
    });
    entry("Jalan tertutup", [&](int x, int y) { DrawRectangle(x - 2, y, 7, 2, ink(palette::Crimson)); });
    entry("Bayang", [&](int x, int y) { DrawRectangle(x, y - 3, 3, 4, ink(palette::Mist)); });
    drawHints(byDevice("Tab tutup peta", "Ketuk Peta untuk menutup"));
}

}  // namespace ss
