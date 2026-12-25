#include "world/Ambience.hpp"

#include <algorithm>
#include <cmath>

#include "core/Palette.hpp"
#include "raylib.h"

namespace ss {
namespace {

constexpr float kGravity = 9.0f;     // pendulum stiffness, per px of length
constexpr float kCrowSight = 84.0f;  // how close the hero gets before a crow flies

Color c8(Color8 c, float a = 1.0f) {
    return Color{c.r, c.g, c.b, static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * 255.0f)};
}
Color pc(palette::Rgba c, float a = 1.0f) {
    return Color{c.r, c.g, c.b, static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * 255.0f)};
}
int px(float v) { return static_cast<int>(std::round(v)); }

}  // namespace

float Ambience::rand01() {
    // xorshift32: small, fast, and separate from the simulation's Rng.
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    state_ ^= state_ << 5;
    return static_cast<float>(state_ & 0xFFFFFF) / static_cast<float>(0x1000000);
}

void Ambience::reset(const RoomData& room, const AreaRow* area, std::uint32_t seed) {
    state_ = seed == 0 ? 0x9E3779B9u : seed;
    time_ = 0.0f;
    flies_.clear();
    leaves_.clear();
    crows_.clear();
    threads_.clear();
    bounds_ = {0.0f, 0.0f, static_cast<float>(room.row.widthTiles * 16), static_cast<float>(room.row.heightTiles * 16)};
    if (area != nullptr) {
        leafA_ = area->palette[3];
        leafB_ = area->palette[5];
        ink_ = area->palette[0];
        fly_ = area->fireflyColor;
    }
    // Counts are per screen width of room, so a long room is as alive as a short one.
    float screens = std::max(1.0f, bounds_.w / 480.0f);
    int nFlies = area != nullptr ? static_cast<int>(static_cast<float>(area->fireflies) * screens) : 0;
    int nLeaves = area != nullptr ? static_cast<int>(static_cast<float>(area->leaves) * screens) : 0;
    for (int i = 0; i < nFlies; ++i) {
        // They keep to the lower two thirds, where the undergrowth is.
        Vec2 p{rand01() * bounds_.w, bounds_.h * (0.3f + 0.6f * rand01())};
        flies_.push_back({p, {0.0f, 0.0f}, rand01() * 6.28f});
    }
    for (int i = 0; i < nLeaves; ++i) leaves_.push_back({{rand01() * bounds_.w, rand01() * bounds_.h}, rand01() * 6.28f, 10.0f + 10.0f * rand01()});
    for (const PropRow& p : room.props) {
        if (p.kind == "crow") crows_.push_back({{p.x, p.y}, {0.0f, 0.0f}, p.flip ? -1.0f : 1.0f, rand01() * 6.28f});
        if (p.kind == "thread") {
            Thread t;
            t.x = p.x;
            t.length = std::max(24.0f, p.y);
            t.angle = (rand01() - 0.5f) * 0.08f;
            t.charm = static_cast<int>(threads_.size() % 3);
            threads_.push_back(t);
        }
    }
}

std::size_t Ambience::crowsPerched() const {
    return static_cast<std::size_t>(std::count_if(crows_.begin(), crows_.end(), [](const Crow& c) { return !c.flying && !c.gone; }));
}

Vec2 Ambience::threadEnd(const Thread& t) const {
    return {t.x + std::sin(t.angle) * t.length, std::cos(t.angle) * t.length};
}

void Ambience::tick(float dt, Vec2 hero, float heroVx, bool reducedMotion) {
    time_ += dt;
    float motion = reducedMotion ? 0.35f : 1.0f;
    for (Firefly& f : flies_) {
        // A slow wander with a pull back toward the middle band.
        f.phase += dt;
        Vec2 want{std::sin(f.phase * 0.7f + f.pos.y * 0.01f) * 9.0f, std::cos(f.phase * 0.5f + f.pos.x * 0.013f) * 6.0f};
        // They shy away from the hero, a little.
        Vec2 d = f.pos - (hero + Vec2{0.0f, -18.0f});
        float dd = d.x * d.x + d.y * d.y;
        if (dd < 40.0f * 40.0f && dd > 1.0f) want += d * (18.0f / std::sqrt(dd));
        f.vel = lerp(f.vel, want, std::min(1.0f, dt * 1.5f));
        f.pos += f.vel * (dt * motion);
        if (f.pos.x < 0.0f) f.pos.x += bounds_.w;
        if (f.pos.x > bounds_.w) f.pos.x -= bounds_.w;
        f.pos.y = std::clamp(f.pos.y, bounds_.h * 0.2f, bounds_.h - 8.0f);
    }
    for (Leaf& l : leaves_) {
        l.phase += dt * 1.6f;
        l.pos.y += l.fall * dt * motion;
        l.pos.x += (std::sin(l.phase) * 14.0f - 6.0f) * dt * motion;
        if (l.pos.y > bounds_.h) {
            l.pos = {rand01() * bounds_.w, -4.0f};
            l.fall = 10.0f + 10.0f * rand01();
        }
        if (l.pos.x < -8.0f) l.pos.x += bounds_.w + 16.0f;
    }
    for (Crow& c : crows_) {
        if (c.gone) continue;
        c.bob += dt;
        if (!c.flying) {
            Vec2 d = hero - c.pos;
            if (std::fabs(d.x) < kCrowSight && std::fabs(d.y) < 70.0f) {
                c.flying = true;
                c.dir = d.x >= 0.0f ? -1.0f : 1.0f;
                c.vel = {c.dir * 50.0f, -70.0f};
            }
            continue;
        }
        c.vel.x = approach(c.vel.x, c.dir * 110.0f, 90.0f * dt);
        c.vel.y = approach(c.vel.y, -60.0f, 60.0f * dt);
        c.pos += c.vel * dt;
        if (c.pos.y < -30.0f || c.pos.x < -40.0f || c.pos.x > bounds_.w + 40.0f) c.gone = true;
    }
    for (Thread& t : threads_) {
        // Pendulum with damping, nudged by a breeze and by the hero brushing past.
        float accel = -kGravity / t.length * 60.0f * std::sin(t.angle);
        accel += std::sin(time_ * 0.8f + t.x * 0.05f) * 0.06f * motion;
        Vec2 end = threadEnd(t);
        Vec2 d = hero + Vec2{0.0f, -20.0f} - end;
        if (std::fabs(d.x) < 16.0f && std::fabs(d.y) < 52.0f) accel += heroVx / t.length * 0.9f;
        t.spin += accel * dt;
        t.spin *= 1.0f - std::min(1.0f, dt * 0.9f);
        t.angle = std::clamp(t.angle + t.spin * dt, -0.7f, 0.7f);
    }
}

void Ambience::drawBack(Vec2 origin, int viewW, int viewH) const {
    for (const Thread& t : threads_) {
        if (t.x - origin.x < -80.0f || t.x - origin.x > static_cast<float>(viewW) + 80.0f) continue;
        // The same crimson as the bosses' threads, so the forest reads as
        // the dalang's workshop: a lit edge on the moon side, then the thread.
        Vec2 end = threadEnd(t);
        constexpr int kSeg = 10;
        Vec2 prev{t.x, 0.0f};
        for (int k = 1; k <= kSeg; ++k) {
            float u = static_cast<float>(k) / kSeg;
            // A slight curve: the top of the thread lags the swing.
            float a = t.angle * (0.6f + 0.4f * u);
            Vec2 p{t.x + std::sin(a) * t.length * u, std::cos(a) * t.length * u};
            Vector2 pa{static_cast<float>(px(prev.x - origin.x)), static_cast<float>(px(prev.y - origin.y))};
            Vector2 pb{static_cast<float>(px(p.x - origin.x)), static_cast<float>(px(p.y - origin.y))};
            DrawLineV({pa.x - 1.0f, pa.y}, {pb.x - 1.0f, pb.y}, pc(palette::CrimsonHi, 0.4f));
            DrawLineV(pa, pb, pc(palette::Crimson, 0.9f));
            prev = p;
        }
        int x = px(end.x - origin.x), y = px(end.y - origin.y);
        DrawRectangle(x - 1, y - 1, 3, 2, pc(palette::Crimson));
        Color wood = pc(palette::BoneShade);
        Color dark = c8(ink_);
        switch (t.charm) {
            case 0:  // a jointed wooden arm, hand down
                DrawRectangle(x - 1, y + 1, 3, 9, wood);
                DrawRectangle(x - 1, y + 10, 3, 1, dark);
                DrawRectangle(x - 1, y + 11, 3, 8, wood);
                DrawRectangle(x - 2, y + 19, 5, 3, wood);
                DrawRectangle(x + 1, y + 2, 1, 16, dark);
                break;
            case 1:  // a cracked face mask
                DrawRectangle(x - 4, y + 1, 9, 10, wood);
                DrawRectangle(x - 3, y + 11, 7, 2, wood);
                DrawRectangle(x - 2, y + 4, 2, 2, dark);
                DrawRectangle(x + 1, y + 4, 2, 2, dark);
                DrawRectangle(x - 1, y + 8, 3, 1, dark);
                DrawLine(x + 3, y + 1, x + 1, y + 7, dark);
                break;
            default:  // a small iron bell
                DrawRectangle(x - 2, y + 1, 5, 2, dark);
                DrawRectangle(x - 3, y + 3, 7, 5, dark);
                DrawRectangle(x - 4, y + 8, 9, 1, dark);
                DrawRectangle(x - 2, y + 3, 1, 4, c8(leafB_, 0.6f));
                break;
        }
    }
    for (const Crow& c : crows_) {
        if (c.flying || c.gone) continue;
        int x = px(c.pos.x - origin.x), y = px(c.pos.y - origin.y);
        if (x < -10 || x > viewW + 10 || y < -10 || y > viewH + 10) continue;
        int f = c.dir > 0.0f ? 1 : -1;
        Color k = c8(ink_);
        // Perched: body, tail down behind, head that dips now and then.
        int dip = std::fmod(c.bob, 3.4f) < 0.35f ? 1 : 0;
        DrawRectangle(x - 3, y - 5, 6, 4, k);
        DrawRectangle(x - 3 * f - (f < 0 ? 1 : 0), y - 3, 2, 3, k);
        DrawRectangle(x + 2 * f - (f < 0 ? 1 : 0), y - 7 + dip, 3, 3, k);
        DrawPixel(x + 4 * f + (f > 0 ? 0 : -1), y - 6 + dip, k);
        DrawPixel(x - 1, y - 1, k);
        DrawPixel(x + 1, y - 1, k);
        DrawPixel(x + 2 * f + (f > 0 ? 1 : -2), y - 6 + dip, c8(leafB_, 0.7f));
    }
}

void Ambience::drawFront(Vec2 origin, int viewW, int viewH) const {
    for (const Leaf& l : leaves_) {
        int x = px(l.pos.x - origin.x), y = px(l.pos.y - origin.y);
        if (x < -4 || x > viewW + 4 || y < -4 || y > viewH + 4) continue;
        // Turning as it falls: wide, then edge-on.
        bool wide = std::sin(l.phase * 1.7f) > 0.0f;
        DrawRectangle(x, y, wide ? 3 : 1, wide ? 1 : 2, c8(wide ? leafB_ : leafA_, 0.85f));
    }
    for (const Crow& c : crows_) {
        if (!c.flying || c.gone) continue;
        int x = px(c.pos.x - origin.x), y = px(c.pos.y - origin.y);
        if (x < -12 || x > viewW + 12 || y < -12 || y > viewH + 12) continue;
        Color k = c8(ink_);
        int f = c.dir > 0.0f ? 1 : -1;
        bool up = std::fmod(c.bob * 9.0f, 2.0f) < 1.0f;
        DrawRectangle(x - 2, y - 1, 5, 2, k);
        DrawRectangle(x + 3 * f - (f < 0 ? 1 : 0), y - 2, 2, 2, k);
        if (up) {
            DrawLine(x - 1, y - 1, x - 5, y - 5, k);
            DrawLine(x + 1, y - 1, x + 4, y - 6, k);
        } else {
            DrawLine(x - 1, y, x - 6, y + 2, k);
            DrawLine(x + 1, y, x + 5, y + 3, k);
        }
    }
}

void Ambience::drawGlow(Vec2 origin, int viewW, int viewH) const {
    for (const Firefly& f : flies_) {
        int x = px(f.pos.x - origin.x), y = px(f.pos.y - origin.y);
        if (x < -6 || x > viewW + 6 || y < -6 || y > viewH + 6) continue;
        // Each one breathes on its own beat: on for a while, then dark.
        float pulse = std::sin(f.phase * 1.3f);
        if (pulse < -0.2f) continue;
        float a = std::clamp((pulse + 0.2f) / 1.2f, 0.0f, 1.0f);
        DrawRectangle(x - 2, y - 1, 5, 3, c8(fly_, 0.10f * a));
        DrawRectangle(x - 1, y - 2, 3, 5, c8(fly_, 0.10f * a));
        DrawRectangle(x - 1, y - 1, 3, 3, c8(fly_, 0.25f * a));
        DrawPixel(x, y, c8(fly_, 0.9f * a));
    }
}

}  // namespace ss
