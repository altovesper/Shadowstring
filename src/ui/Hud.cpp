#include "ui/Hud.hpp"

#include <cctype>
#include <cmath>
#include <string>

#include "core/Palette.hpp"
#include "core/Settings.hpp"
#include "entities/Boss.hpp"
#include "entities/Player.hpp"
#include "raylib.h"
#include "ui/Text.hpp"
#include "world/WorldSim.hpp"

namespace ss {
namespace {

constexpr int kMargin = 8;

Color rgba(palette::Rgba c, float a) {
    return Color{c.r, c.g, c.b, static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * static_cast<float>(c.a))};
}

// A 7 x 7 pixel diamond, filled or as an outline.
void diamond(int x, int y, Color fill, bool solid) {
    static constexpr int widths[7] = {1, 3, 5, 7, 5, 3, 1};
    for (int r = 0; r < 7; ++r) {
        int w = widths[r];
        int left = x + 3 - w / 2;
        if (solid) {
            DrawRectangle(left, y + r, w, 1, fill);
        } else {
            DrawRectangle(left, y + r, 1, 1, fill);
            DrawRectangle(left + w - 1, y + r, 1, 1, fill);
        }
    }
}

}  // namespace

Hud::Hud(EventBus& bus) {
    subscriptions_.push_back(bus.subscribe(EventKind::EmberChanged, [this](const GameEvent& e) {
        const auto& ev = std::get<EmberChanged>(e);
        if (ev.delta > 0) {
            emberFlash_ = 14;
            emberFlashIndex_ = ev.ember - 1;
        }
    }));
}

void Hud::tick(const WorldSim& world) {
    const Player& hero = world.player();
    if (emberFlash_ > 0) --emberFlash_;
    if (hpFlash_ > 0) --hpFlash_;
    if (lastHp_ >= 0 && hero.health.current < lastHp_) {
        hpFlash_ = 40;
        hpFlashIndex_ = hero.health.current;
    }
    lastHp_ = hero.health.current;
    // Count Keping up rather than jumping, so a kill reads as income.
    if (shardsShown_ < hero.shards() && world.ticks() % 3 == 0) ++shardsShown_;
    if (shardsShown_ > hero.shards()) shardsShown_ = hero.shards();

    // Fade to 40% after 4 s of standing still with no monster near.
    bool calm = std::fabs(hero.body.velocity.x) < 1.0f && !world.enemyNear(220.0f) && hpFlash_ == 0 && emberFlash_ == 0;
    idleTicks_ = calm ? idleTicks_ + 1 : 0;
    float target = idleTicks_ > 480 ? 0.4f : 1.0f;
    opacity_ += (target - opacity_) * 0.05f;

    // Boss bar: in once the intro ends, out as the boss collapses.
    const Boss* boss = world.boss();
    bool show = boss != nullptr && boss->engaged() && !boss->inIntro() && !(boss->defeated() && boss->stateTicks() > 90);
    bossBar_ = std::clamp(bossBar_ + (show ? 1.0f : -1.0f) / 24.0f, 0.0f, 1.0f);
    if (boss != nullptr) {
        float hp = boss->hpFraction();
        if (hp < lastBossHp_) bossTrailHold_ = 30;
        lastBossHp_ = hp;
        if (bossTrailHold_ > 0) --bossTrailHold_;
        else bossTrail_ = std::max(hp, bossTrail_ - 0.006f);
        if (bossTrail_ < hp) bossTrail_ = hp;
    } else {
        bossTrail_ = lastBossHp_ = 1.0f;
    }
}

void Hud::drawBossBar(const WorldSim& world) const {
    const Boss* boss = world.boss();
    if (boss == nullptr || bossBar_ <= 0.0f) return;
    float a = bossBar_;
    // docs/ART_DIRECTION.md 4.2: a 3 px bar across the bottom, a notch at
    // each phase threshold, the name above it in spaced capitals.
    constexpr int kW = 300, kH = 3;
    int x = 240 - kW / 2;
    int y = 270 - 16;
    const std::string& name = boss->row().nameId;
    std::string caps;
    for (char c : name) caps += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    int nw = spacedWidth(caps.c_str(), 1, 2);
    drawSpaced(caps.c_str(), x, y - textHeight(1, FontRole::Display) - 4, 1, 2, rgba(palette::Bone, a));
    (void)nw;
    // Ink well, drained trail, then the live share in crimson.
    DrawRectangle(x - 1, y - 1, kW + 2, kH + 2, rgba(palette::Ink, a * 0.9f));
    DrawRectangle(x, y, kW, kH, rgba(palette::Night2, a));
    int trail = static_cast<int>(std::round(bossTrail_ * kW));
    int live = static_cast<int>(std::round(boss->hpFraction() * kW));
    DrawRectangle(x, y, trail, kH, rgba(palette::Bone, a * 0.55f));
    DrawRectangle(x, y, live, kH, rgba(palette::Crimson, a));
    DrawRectangle(x, y, live, 1, rgba(palette::CrimsonHi, a));
    for (std::size_t i = 1; i < boss->phases().size(); ++i) {
        int nx = x + boss->phases()[i].row->hpThresholdPct * kW / 100;
        bool passed = boss->phaseIndex() >= i;
        DrawRectangle(nx, y - 2, 1, kH + 4, rgba(passed ? palette::Mist : palette::Bone, a));
    }
}

void Hud::draw(const WorldSim& world, const Settings&) const {
    const Player& hero = world.player();
    float a = opacity_;
    int x = kMargin;
    int y = kMargin;

    // HP: bone diamonds, empty ones as a mist outline; the one just lost flashes crimson.
    for (int i = 0; i < hero.health.max; ++i) {
        int dx = x + i * 10;
        bool full = i < hero.health.current;
        diamond(dx + 1, y + 1, rgba(palette::Ink, a * 0.9f), true);  // 1 px ink edge
        if (full) {
            diamond(dx, y, rgba(palette::Bone, a), true);
        } else if (i == hpFlashIndex_ && hpFlash_ > 0 && (hpFlash_ / 4) % 2 == 0) {
            diamond(dx, y, rgba(palette::CrimsonHi, a), true);
        } else {
            diamond(dx, y, rgba(palette::Mist, a), false);
        }
    }

    // Bara: 3 x 6 bars; during a heal the three about to be spent pulse.
    int by = y + 11;
    bool healing = hero.state() == PlayerStateId::Heal;
    for (int i = 0; i < hero.emberMax(); ++i) {
        int bx = x + i * 5;
        bool lit = i < hero.ember();
        DrawRectangle(bx + 1, by + 1, 3, 6, rgba(palette::Ink, a * 0.9f));
        Color c = lit ? rgba(palette::Ember, a) : rgba(palette::Rule, a);
        if (lit && emberFlash_ > 0 && i == emberFlashIndex_) c = rgba(palette::Lamp, a);
        if (lit && healing && i >= hero.ember() - 3) {
            float pulse = 0.55f + 0.45f * std::sin(static_cast<float>(hero.healProgress()) * 0.4f);
            c = rgba(palette::Lamp, a * pulse);
        }
        DrawRectangle(bx, by, 3, 6, c);
    }

    // Keping, right-aligned in the top-right corner with a 7 px coin.
    const char* shards = formatThousands(shardsShown_);
    int tw = textWidth(shards, 1);
    int cx = 480 - kMargin - tw;
    drawOutlined(shards, cx, y, 1, rgba(palette::Coin, a), rgba(palette::Ink, a));
    int coinX = cx - 11;
    DrawRectangle(coinX + 1, y + 1, 7, 7, rgba(palette::Ink, a * 0.9f));
    DrawRectangle(coinX + 1, y, 5, 7, rgba(palette::Coin, a));
    DrawRectangle(coinX, y + 1, 7, 5, rgba(palette::Coin, a));
    DrawRectangle(coinX + 2, y + 2, 3, 3, rgba(palette::BoneShade, a));

    drawBossBar(world);
}

}  // namespace ss
