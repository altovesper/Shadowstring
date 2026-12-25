#include "entities/ShadowStrings.hpp"

#include <cmath>

#include "core/Palette.hpp"
#include "raylib.h"

namespace ss {
namespace {

constexpr float kGravity = 420.0f;
constexpr int kIterations = 10;
constexpr int kFadeTicks = 40;     // the dropped piece fades out (docs/ART_DIRECTION.md 5)
constexpr int kEmberTicks = 6;     // the cut end glows ember before it cools to crimson
constexpr float kFan = 2.6f;  // the threads fan up to a control bar above the screen

// Where thread `i` is tied above the screen: spread out from the hooks'
// middle in the same order as the hooks, so threads never cross.
float anchorFor(const std::array<Vec2, ShadowStrings::kMaxStrings>& hooks, std::size_t count, std::size_t i) {
    float mid = 0.0f;
    for (std::size_t k = 0; k < count; ++k) mid += hooks[k].x;
    mid /= static_cast<float>(count);
    return mid + (hooks[i].x - mid) * kFan;
}

Color col(palette::Rgba c, float a) {
    return Color{c.r, c.g, c.b, static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * 255.0f)};
}

}  // namespace

void ShadowStrings::reset(std::size_t count, const std::array<Vec2, kMaxStrings>& hooks, float anchorY) {
    count_ = std::min(count, kMaxStrings);
    anchorY_ = anchorY;
    for (std::size_t i = 0; i < count_; ++i) {
        Rope& r = ropes_[i];
        r = Rope{};
        r.anchorX = anchorFor(hooks, count_, i);
        r.swayPhase = 1.7f * static_cast<float>(i);
        Vec2 top{r.anchorX, anchorY};
        float length = std::sqrt((hooks[i].x - top.x) * (hooks[i].x - top.x) + (hooks[i].y - top.y) * (hooks[i].y - top.y));
        r.segment = length * 1.02f / static_cast<float>(kNodes - 1);  // a touch of slack
        for (std::size_t n = 0; n < kNodes; ++n) {
            float t = static_cast<float>(n) / static_cast<float>(kNodes - 1);
            Vec2 p = lerp(top, hooks[i], t);
            r.nodes[n] = {p, p};
        }
    }
}

void ShadowStrings::integrate(std::array<Node, kNodes>& nodes, std::size_t n, float dt, Vec2 force, float damping) {
    for (std::size_t k = 0; k < n; ++k) {
        Node& nd = nodes[k];
        Vec2 v = (nd.p - nd.prev) * damping;
        nd.prev = nd.p;
        nd.p = nd.p + v + force * (dt * dt);
    }
}

void ShadowStrings::constrain(std::array<Node, kNodes>& nodes, std::size_t n, float segment, bool pinTop, Vec2 top,
                              bool pinBottom, Vec2 bottom) {
    if (n < 2) return;
    for (int it = 0; it < kIterations; ++it) {
        if (pinTop) nodes[0].p = top;
        if (pinBottom) nodes[n - 1].p = bottom;
        for (std::size_t k = 0; k + 1 < n; ++k) {
            Vec2 a = nodes[k].p, b = nodes[k + 1].p;
            Vec2 d = b - a;
            float len = std::sqrt(d.x * d.x + d.y * d.y);
            if (len < 1e-4f) continue;
            float diff = (len - segment) / len;
            bool fixA = (k == 0 && pinTop), fixB = (k + 1 == n - 1 && pinBottom);
            if (fixA && fixB) continue;
            float wa = fixA ? 0.0f : (fixB ? 1.0f : 0.5f);
            float wb = fixB ? 0.0f : (fixA ? 1.0f : 0.5f);
            nodes[k].p = a + d * (diff * wa);
            nodes[k + 1].p = b - d * (diff * wb);
        }
    }
    if (pinTop) nodes[0].p = top;
    if (pinBottom) nodes[n - 1].p = bottom;
}

void ShadowStrings::tick(float dt, const std::array<Vec2, kMaxStrings>& hooks, float time) {
    for (std::size_t i = 0; i < count_; ++i) {
        Rope& r = ropes_[i];
        // The anchor follows the hook on a soft spring, so a moving boss
        // drags its threads into a lean that settles back.
        float target = anchorFor(hooks, count_, i);
        r.anchorVx += ((target - r.anchorX) * 18.0f - r.anchorVx * 6.5f) * dt;
        r.anchorX += r.anchorVx * dt;
        // A slow sway, about 0.5 Hz, different per thread.
        Vec2 wind{std::sin(time * 3.1f + r.swayPhase) * 26.0f, 0.0f};
        if (!r.cut) {
            integrate(r.nodes, kNodes, dt, Vec2{wind.x, kGravity}, 0.985f);
            constrain(r.nodes, kNodes, r.segment, true, {r.anchorX, anchorY_}, true, hooks[i]);
            continue;
        }
        // Upper piece: pinned above, its free end whips upward and the
        // thread is reeled out of view.
        Piece& up = r.upper;
        if (up.n > 1) {
            ++up.age;
            up.segment = std::max(0.5f, up.segment * 0.985f);
            integrate(up.nodes, up.n, dt, Vec2{wind.x * 0.5f, kGravity * 0.6f}, 0.97f);
            constrain(up.nodes, up.n, up.segment, true, {r.anchorX, anchorY_}, false, {});
            up.alpha = std::clamp(1.0f - static_cast<float>(up.age - 50) / 30.0f, 0.0f, 1.0f);
        }
        Piece& low = r.lower;
        if (low.n > 1 && low.alpha > 0.0f) {
            ++low.age;
            integrate(low.nodes, low.n, dt, Vec2{wind.x * 0.3f, kGravity}, 0.99f);
            constrain(low.nodes, low.n, low.segment, false, {}, false, {});
            low.alpha = std::clamp(1.0f - static_cast<float>(low.age) / kFadeTicks, 0.0f, 1.0f);
        }
    }
}

Vec2 ShadowStrings::cut(std::size_t index) {
    if (index >= count_) return {};
    Rope& r = ropes_[index];
    if (r.cut) return r.lower.nodes[0].p;  // already cut
    r.cut = true;
    std::size_t at = kNodes * 2 / 3;  // a little above the hook
    // One segment is lost at the cut, so the gap shows even while hit-stop
    // holds the frame.
    Piece& up = r.upper;
    up = Piece{};
    up.n = at;
    up.segment = r.segment;
    up.pinTop = true;
    up.age = 0;
    for (std::size_t k = 0; k < up.n; ++k) up.nodes[k] = r.nodes[k];
    // Recoil: the freed end snaps up and away from the cut.
    for (std::size_t k = up.n / 2; k < up.n; ++k) {
        float t = static_cast<float>(k - up.n / 2) / static_cast<float>(up.n - up.n / 2);
        up.nodes[k].prev = up.nodes[k].p + Vec2{0.0f, 7.0f * t};
    }
    Piece& low = r.lower;
    low = Piece{};
    low.n = kNodes - at - 1;
    low.segment = r.segment;
    low.age = 0;
    for (std::size_t k = 0; k < low.n; ++k) low.nodes[k] = r.nodes[at + 1 + k];
    for (std::size_t k = 0; k < low.n; ++k) low.nodes[k].prev = low.nodes[k].p + Vec2{0.0f, -1.5f};
    return (r.nodes[at - 1].p + r.nodes[at + 1].p) * 0.5f;
}

std::size_t ShadowStrings::intact() const {
    std::size_t n = 0;
    for (std::size_t i = 0; i < count_; ++i)
        if (!ropes_[i].cut) ++n;
    return n;
}

void ShadowStrings::drawChain(const std::array<Node, kNodes>& nodes, std::size_t n, Vec2 origin, float alpha,
                              float reveal, float topY, int emberEnd) {
    if (n < 2 || alpha <= 0.0f) return;
    // During the entrance the threads unroll from the top: hide what is below the reveal line.
    float limitY = topY + (nodes[n - 1].p.y - topY + 40.0f) * reveal;
    for (std::size_t k = 0; k + 1 < n; ++k) {
        Vec2 a = nodes[k].p - origin, b = nodes[k + 1].p - origin;
        if (nodes[k].p.y > limitY) break;
        bool ember = (emberEnd == 1 && k + 2 >= n) || (emberEnd == 0 && k == 0);
        palette::Rgba body = ember ? palette::Ember : palette::Crimson;
        Vector2 pa{std::round(a.x), std::round(a.y)}, pb{std::round(b.x), std::round(b.y)};
        // Lit edge on the moon side (left), then the thread itself.
        DrawLineV({pa.x - 1.0f, pa.y}, {pb.x - 1.0f, pb.y}, col(palette::CrimsonHi, alpha * 0.55f));
        DrawLineV(pa, pb, col(body, alpha));
    }
}

void ShadowStrings::draw(Vec2 origin) const {
    for (std::size_t i = 0; i < count_; ++i) {
        const Rope& r = ropes_[i];
        if (!r.cut) {
            drawChain(r.nodes, kNodes, origin, opacity_, reveal_, anchorY_, -1);
            if (reveal_ >= 1.0f) {
                // The knot where the thread bites into the cloth.
                Vec2 k = r.nodes[kNodes - 1].p - origin;
                int x = static_cast<int>(std::round(k.x)), y = static_cast<int>(std::round(k.y));
                DrawRectangle(x - 1, y - 1, 3, 3, col(palette::Crimson, opacity_));
                DrawRectangle(x - 1, y - 1, 1, 1, col(palette::CrimsonHi, opacity_));
            }
            continue;
        }
        drawChain(r.upper.nodes, r.upper.n, origin, r.upper.alpha * opacity_, 1.0f, anchorY_,
                  r.upper.age < kEmberTicks ? 1 : -1);
        drawChain(r.lower.nodes, r.lower.n, origin, r.lower.alpha * opacity_, 1.0f, anchorY_,
                  r.lower.age < kEmberTicks ? 0 : -1);
    }
}

}  // namespace ss
