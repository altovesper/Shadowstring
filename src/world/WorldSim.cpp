#include "world/WorldSim.hpp"

#include <array>
#include <cmath>

#include "controllers/PlayerController.hpp"
#include "core/AssetCache.hpp"
#include "core/Palette.hpp"
#include "core/Scene.hpp"
#include "core/Settings.hpp"
#include "core/Tuning.hpp"
#include "data/ContentDb.hpp"
#include "entities/Campfire.hpp"
#include "entities/Enemy.hpp"
#include "entities/Player.hpp"
#include "factories/SpriteLibrary.hpp"
#include "raylib.h"

namespace ss {
namespace {

constexpr int kViewW = tuning::kViewW;
constexpr int kViewH = tuning::kViewH;
constexpr int kRespawnDelay = 150;  // ticks of the death animation before the fade
constexpr int kFadeTicks = 30;
constexpr std::size_t kMaxMotes = 24;

Color rgba(palette::Rgba c, float a = 1.0f) {
    return Color{c.r, c.g, c.b, static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * static_cast<float>(c.a))};
}

const Texture2D* buildLut(AssetCache& assets, const AreaRow& area) {
    if (const Texture2D* t = assets.cached("lut/" + area.id)) return t;
    Image img = GenImageColor(8, 1, BLACK);
    auto* px = static_cast<Color*>(img.data);
    for (int i = 0; i < 8; ++i) {
        const Color8& c = area.palette[static_cast<std::size_t>(i)];
        px[i] = Color{c.r, c.g, c.b, 255};
    }
    return assets.adopt("lut/" + area.id, img);
}

}  // namespace

WorldSim::WorldSim(Services services, const std::string& roomId)
    : services_(services),
      roomId_(roomId),
      attacks_(services.content),
      entityFactory_(services.content, attacks_, services.sprites),
      roomFactory_(services.content, entityFactory_) {
    particles_.clear();
    room_ = roomFactory_.build(roomId_);
    const AnimSet* heroAnims = services_.sprites != nullptr ? services_.sprites->find("hero") : nullptr;
    player_ = std::make_unique<Player>(attacks_, heroAnims);
    player_->setId(EntityId{1});
    auto controller = std::make_unique<PlayerController>();
    playerController_ = controller.get();
    player_->setController(std::move(controller));
    player_->spawnAt(campfirePoint() + Vec2{18.0f, 0.0f}, Facing::Right);
    camera_.reset(player_->position(), room_->pixelBounds());

    if (services_.assets != nullptr) {
        AssetCache& assets = *services_.assets;
        const RoomRow& row = room_->row();
        backdrop_ = std::make_unique<Backdrop>(*services_.content.backdrop(row.backdropId), assets);
        tileSheet_ = assets.texture("assets/tiles/gothicvania-swamp/Evironment/tileset.png");
        glow_ = proceduralTexture(assets, "procedural:glow");
        shafts_ = proceduralTexture(assets, "procedural:shafts");
        shader_.load(assets);
        if (const AreaRow* area = services_.content.area(row.areaId)) shader_.setLut(buildLut(assets, *area));
        particles_.setSheets({assets.texture("assets/vfx/pixel-battle-effects/Effect 2 - Sprite Sheet.png"),
                              assets.texture("assets/vfx/pixel-battle-effects/Effect 3 - Sprite Sheet.png"),
                              assets.texture("assets/vfx/smoke-puff/smoke_5.png")});
    }

    // Combat never calls the camera or the HUD; they listen for events.
    subscriptions_.push_back(bus_.subscribe(EventKind::Hit, [this](const GameEvent& e) {
        const auto& hit = std::get<HitEvent>(e);
        camera_.addTrauma(hit.trauma);
        if (hit.targetIsPlayer) hurtPulse_ = 1.0f;
    }));
    subscriptions_.push_back(bus_.subscribe(EventKind::Death, [this](const GameEvent& e) {
        if (std::get<DeathEvent>(e).isPlayer) respawnTicks_ = 0;
    }));

    // Let the room settle a moment so the first frame already has motes and flames.
    for (int i = 0; i < 240; ++i) spawnAmbientMotes();
}

WorldSim::~WorldSim() = default;

Vec2 WorldSim::campfirePoint() const {
    for (const SpawnRow& s : room_->data().spawns)
        if (s.kind == SpawnKind::Campfire) return {s.x, s.y};
    return {48.0f, room_->pixelBounds().bottom() * 0.5f};
}

TickContext WorldSim::makeContext() {
    return TickContext{room_->tiles(), bus_, particles_, hitStop_, rng_, services_.settings, player_.get(), tick_,
                       tuning::kDt};
}

std::size_t WorldSim::enemiesAlive() const {
    std::size_t n = 0;
    for (const auto& e : room_->entities())
        if (e->kind() == Entity::Kind::Enemy && e->alive() && !static_cast<const Enemy&>(*e).dying()) ++n;
    return n;
}

bool WorldSim::enemyNear(float radius) const {
    for (const auto& e : room_->entities()) {
        if (e->kind() != Entity::Kind::Enemy || static_cast<const Enemy&>(*e).dying()) continue;
        Vec2 d = e->position() - player_->position();
        if (std::fabs(d.x) < radius && std::fabs(d.y) < radius) return true;
    }
    return false;
}

void WorldSim::tick(const InputFrame& input) {
    ++tick_;
    TickContext ctx = makeContext();
    float dt = tuning::kDt;

    // 1. Remember where everything was, for interpolated drawing.
    player_->storePrevious();
    for (auto& e : room_->entities()) e->storePrevious();

    hurtPulse_ = std::max(0.0f, hurtPulse_ - dt * 2.2f);
    if (respawnTicks_ < 0) fade_ = std::max(0.0f, fade_ - 1.0f / kFadeTicks);

    // 2. Hit-stop freezes the world; camera, shake and particles keep moving.
    if (hitStop_.active()) {
        hitStop_.tick();
        camera_.tick(*player_, room_->pixelBounds(), dt);
        particles_.tick(dt);
        if (backdrop_) backdrop_->tick(dt);
        return;
    }

    // 3. Controllers turn input and AI into commands.
    playerController_->feed(input);
    player_->think(ctx);
    for (auto& e : room_->entities()) e->think(ctx);
    // 4. State machines and abilities.
    player_->act(ctx);
    for (auto& e : room_->entities()) e->act(ctx);
    // 5. Physics against the tile grid.
    player_->move(ctx);
    for (auto& e : room_->entities()) e->move(ctx);
    // 7. Hits, hero first.
    combat_.resolve(*player_, room_->entities(), ctx);
    // 9. Deliver this tick's events.
    bus_.dispatch();
    // Timers and animation advance after combat has read this tick's windows.
    player_->settle(ctx);
    for (auto& e : room_->entities()) e->settle(ctx);
    // 10. Bury the dead.
    room_->removeDead();
    // 12. Camera and ambience.
    camera_.tick(*player_, room_->pixelBounds(), dt);
    particles_.tick(dt);
    if (backdrop_) backdrop_->tick(dt);
    spawnAmbientMotes();

    if (respawnTicks_ >= 0) {
        ++respawnTicks_;
        if (respawnTicks_ > kRespawnDelay) fade_ = std::min(1.0f, fade_ + 1.0f / kFadeTicks);
        if (respawnTicks_ > kRespawnDelay + kFadeTicks) respawn();
    }
}

void WorldSim::respawn() {
    // Rising at the campfire resets the room, as resting would.
    respawnTicks_ = -1;
    room_ = roomFactory_.build(roomId_);
    particles_.clear();
    hitStop_.clear();
    player_->spawnAt(campfirePoint() + Vec2{18.0f, 0.0f}, Facing::Right);
    camera_.reset(player_->position(), room_->pixelBounds());
}

void WorldSim::spawnAmbientMotes() {
    // Dust in the moonlight: at most 24 on screen, near the key light.
    if (particles_.motes() >= kMaxMotes) return;
    if (rng_.unit() > 0.08f) return;
    const RoomRow& row = room_->row();
    Vec2 view = camera_.view(1.0f);
    Vec2 light{static_cast<float>(row.keyLightX), static_cast<float>(row.keyLightY)};
    auto radius = static_cast<float>(row.keyLightRadius);
    Vec2 at{view.x + rng_.range(0.0f, static_cast<float>(kViewW)), view.y + rng_.range(10.0f, static_cast<float>(kViewH) - 20.0f)};
    float dx = at.x - light.x, dy = at.y - light.y;
    if (dx * dx + dy * dy > radius * radius) return;
    particles_.mote(at, rng_);
}

void WorldSim::render(float alpha) {
    if (services_.assets == nullptr) return;
    const Settings& settings = services_.settings;
    Vec2 view = camera_.view(alpha) + camera_.shake(settings.effectiveShake());
    Vec2 origin{roundPx(view.x), roundPx(view.y)};
    lastOrigin_ = origin;
    RenderContext rc{origin, alpha, shader_, settings, tick_};

    // Below the painted layers: the deep shadow colour of the area, so pits read as depth.
    ClearBackground(Color{0x0E, 0x14, 0x2F, 255});
    shader_.begin();
    if (backdrop_) backdrop_->drawBehind(origin, kViewW, kViewH, shader_);

    // Key light: moonlight shafts and a soft halo, added on top of the far layers.
    const RoomRow& row = room_->row();
    Color key{row.keyLightColor.r, row.keyLightColor.g, row.keyLightColor.b, 255};
    BeginBlendMode(BLEND_ADDITIVE);
    if (shafts_ != nullptr) {
        float sx = roundPx(static_cast<float>(row.keyLightX) - origin.x * 0.35f);
        DrawTextureEx(*shafts_, {sx - 40.0f, -origin.y * 0.15f - 10.0f}, 0.0f, 1.0f, Color{key.r, key.g, key.b, 26});
    }
    if (glow_ != nullptr) {
        float r = static_cast<float>(row.keyLightRadius);
        Vector2 at{static_cast<float>(row.keyLightX) - origin.x * 0.1f - r, static_cast<float>(row.keyLightY) - origin.y * 0.1f - r};
        DrawTextureEx(*glow_, at, 0.0f, 2.0f * r / static_cast<float>(glow_->width), Color{key.r, key.g, key.b, 40});
    }
    EndBlendMode();

    // Play layer: tiles through the area palette (never brighter than level 5).
    if (tileSheet_ != nullptr) {
        shader_.apply({.palette = true, .paletteGain = 1.25f, .maxLevel = 5.0f});
        room_->tiles().draw(*tileSheet_, origin, kViewW, kViewH);
        shader_.apply({.palette = true, .paletteGain = 2.0f, .maxLevel = 4.0f});
        room_->tiles().drawDecor(*tileSheet_, origin, false);
        shader_.reset();
    }
    for (const auto& e : room_->entities())
        if (e->kind() != Entity::Kind::Enemy) e->draw(rc);
    for (const auto& e : room_->entities())
        if (e->kind() == Entity::Kind::Enemy) e->draw(rc);
    player_->draw(rc);
    if (tileSheet_ != nullptr) {
        shader_.apply({.palette = true, .paletteGain = 1.0f, .maxLevel = 3.0f});
        room_->tiles().drawDecor(*tileSheet_, origin, true);
        shader_.reset();
    }
    particles_.draw(origin, alpha, shader_, false);

    // Point lights: the campfire glow, flickering.
    BeginBlendMode(BLEND_ADDITIVE);
    particles_.draw(origin, alpha, shader_, true);
    if (glow_ != nullptr) {
        for (const auto& e : room_->entities()) {
            if (e->kind() != Entity::Kind::Campfire) continue;
            const auto& fire = static_cast<const Campfire&>(*e);
            Vec2 at = fire.renderPosition(alpha) - origin;
            float r = 70.0f * fire.flicker();
            DrawTextureEx(*glow_, {roundPx(at.x - r), roundPx(at.y - 8.0f - r)}, 0.0f, 2.0f * r / static_cast<float>(glow_->width),
                          rgba(palette::Ember, 0.32f));
            float r2 = 22.0f * fire.flicker();
            DrawTextureEx(*glow_, {roundPx(at.x - r2), roundPx(at.y - 8.0f - r2)}, 0.0f, 2.0f * r2 / static_cast<float>(glow_->width),
                          rgba(palette::Lamp, 0.35f));
        }
    }
    EndBlendMode();

    if (backdrop_) backdrop_->drawFront(origin, kViewW, kViewH, shader_);
    shader_.end();

    // A low wash of fog colour over the bottom of the view grounds the scene.
    if (backdrop_) {
        const Color8& f = backdrop_->row().fogColor;
        DrawRectangleGradientV(0, kViewH - 70, kViewW, 70, Color{f.r, f.g, f.b, 0}, Color{f.r, f.g, f.b, 46});
    }
}

void WorldSim::drawDebug(const Viewport& vp, float alpha) const {
    Vec2 origin = lastOrigin_;
    auto toScreen = [&](const Rect& r) {
        return Rectangle{vp.x + (r.x - origin.x) * vp.scale, vp.y + (r.y - origin.y) * vp.scale, r.w * vp.scale, r.h * vp.scale};
    };
    auto outline = [&](const Rect& r, Color c) { DrawRectangleLinesEx(toScreen(r), 1.0f, c); };
    const Color body{240, 240, 240, 200}, hurt{90, 220, 120, 230}, hit{235, 70, 60, 240}, sensor{90, 150, 255, 140};

    // Camera dead zone around the focus point.
    Vec2 f = camera_.focus();
    outline({f.x - tuning::camera::kDeadzoneW * 0.5f, f.y - tuning::camera::kDeadzoneH * 0.5f, tuning::camera::kDeadzoneW,
             tuning::camera::kDeadzoneH},
            Color{240, 160, 75, 120});

    std::array<Rect, 4> boxes{};
    for (const auto& e : room_->entities()) {
        if (e->kind() != Entity::Kind::Enemy) continue;
        const auto& enemy = static_cast<const Enemy&>(*e);
        outline(enemy.bounds(), body);
        outline(enemy.hurtRect(), hurt);
        std::size_t n = enemy.attackBox().activeRects(enemy.position(), enemy.facing, boxes);
        for (std::size_t i = 0; i < n; ++i) DrawRectangleRec(toScreen(boxes[i]), Color{235, 70, 60, 110});
        for (std::size_t i = 0; i < n; ++i) outline(boxes[i], hit);
        auto aggro = static_cast<float>(enemy.archetype().aggroRangePx);
        Vec2 p = enemy.renderPosition(alpha);
        outline({p.x - aggro, p.y - 2.0f, aggro * 2.0f, 2.0f}, sensor);
        Rectangle b = toScreen(enemy.bounds());
        DrawText(TextFormat("%s %d/%d", enemy.stateName(), enemy.health.current, enemy.health.max), static_cast<int>(b.x),
                 static_cast<int>(b.y) - 22, 20, Color{230, 220, 198, 255});
    }
    const Player& hero = *player_;
    outline(hero.bounds(), body);
    outline(hero.hurtRect(), hurt);
    std::size_t n = hero.attackBox().activeRects(hero.position(), hero.facing, boxes);
    for (std::size_t i = 0; i < n; ++i) DrawRectangleRec(toScreen(boxes[i]), Color{235, 70, 60, 110});
    for (std::size_t i = 0; i < n; ++i) outline(boxes[i], hit);
}

}  // namespace ss
