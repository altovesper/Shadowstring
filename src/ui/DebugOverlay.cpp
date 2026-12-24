#include "ui/DebugOverlay.hpp"

#include "core/Scene.hpp"
#include "core/Settings.hpp"
#include "entities/Player.hpp"
#include "raylib.h"
#include "world/WorldSim.hpp"

namespace ss {

FrameStats& frameStats() {
    static FrameStats stats;
    return stats;
}

void drawDebugPanel(const WorldSim& world, const Viewport& vp, const Settings& settings) {
    const FrameStats& s = frameStats();
    const Player& hero = world.player();
    const PlayerIntent& in = hero.intent();
    char lines[12][96];
    int n = 0;
    auto line = [&](const char* text) { TextCopy(lines[n++], text); };
    line(TextFormat("%d fps  frame %.2f ms  update %.2f ms  render %.2f ms", s.fps, s.frameMs, s.updateMs, s.renderMs));
    line(TextFormat("tick %llu  ticks/frame %d  hit-stop %d", static_cast<unsigned long long>(world.ticks()), s.ticksThisFrame,
                    world.hitStop().remaining()));
    line(TextFormat("hero %s  pos %.1f, %.1f  vel %.0f, %.0f", hero.stateName(), hero.position().x, hero.position().y,
                    hero.body.velocity.x, hero.body.velocity.y));
    line(TextFormat("grounded %d  coyote %d  jump buf %d  attack buf %d  dash buf %d", hero.body.grounded ? 1 : 0, hero.coyote(),
                    in.jumpBuffer, in.attackBuffer, in.dashBuffer));
    line(TextFormat("hp %d/%d  bara %d  keping %d  i-frames %d", hero.health.current, hero.health.max, hero.ember(), hero.shards(),
                    hero.hurtbox.invulnerableTicks));
    line(TextFormat("enemies %d  particles %d/512  trauma %.2f  reduced motion %s", static_cast<int>(world.enemiesAlive()),
                    static_cast<int>(world.particles().live()), world.camera().trauma(), settings.reducedMotion ? "on" : "off"));
    line("F1 debug   F2 reduced motion   white body  green hurtbox  red hitbox  blue aggro");

    int x = static_cast<int>(vp.x) + 12;
    int y = static_cast<int>(vp.y + 270.0f * vp.scale) - 12 - n * 22;
    DrawRectangle(x - 6, y - 6, 760, n * 22 + 8, Color{11, 14, 26, 200});
    for (int i = 0; i < n; ++i) DrawText(lines[i], x, y + i * 22, 20, Color{230, 220, 198, 255});
}

}  // namespace ss
