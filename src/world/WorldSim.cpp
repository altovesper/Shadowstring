#include "world/WorldSim.hpp"

#include <array>
#include <cmath>

#include "abilities/Dash.hpp"
#include "controllers/PlayerController.hpp"
#include "core/AssetCache.hpp"
#include "core/Palette.hpp"
#include "core/Scene.hpp"
#include "core/Settings.hpp"
#include "core/Tuning.hpp"
#include "data/ContentDb.hpp"
#include "entities/Boss.hpp"
#include "entities/Campfire.hpp"
#include "entities/Enemy.hpp"
#include "entities/Player.hpp"
#include "entities/Shade.hpp"
#include "factories/SpriteLibrary.hpp"
#include "raylib.h"

namespace ss {
namespace {

constexpr int kViewW = tuning::kViewW;
constexpr int kViewH = tuning::kViewH;
constexpr int kRespawnDelay = 150;  // ticks of the death animation before the fade
constexpr int kFadeTicks = 30;
constexpr std::size_t kMaxMotes = 24;
constexpr int kDoorFadeTicks = 14;    // room change: fade out, swap, fade in
constexpr float kGateTriggerX = 72.0f;  // px past the arena door before it seals
constexpr int kSlowMoTicks = 90;      // docs/FONDASI.md 7.4: boss defeat, 0.4x
constexpr float kSlowMoRate = 0.4f;
constexpr int kRewardCardMin = 90;    // the card cannot be dismissed before this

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
    bindRoom();
    const AnimSet* heroAnims = services_.sprites != nullptr ? services_.sprites->find("hero") : nullptr;
    player_ = std::make_unique<Player>(attacks_, heroAnims);
    player_->setId(EntityId{1});
    auto controller = std::make_unique<PlayerController>();
    playerController_ = controller.get();
    player_->setController(std::move(controller));
    player_->spawnAt(campfirePoint() + Vec2{18.0f, 0.0f}, Facing::Right);
    respawnRoom_ = roomId_;
    respawnAt_ = campfirePoint();
    lastGround_ = player_->position();
    camera_.reset(player_->position(), room_->pixelBounds());

    if (services_.assets != nullptr) {
        AssetCache& assets = *services_.assets;
        const RoomRow& row = room_->row();
        backdropRow_ = services_.content.backdrop(row.backdropId);
        backdrop_ = std::make_unique<Backdrop>(*backdropRow_, assets);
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
    // A string snaps: the arena's light shifts to the next phase.
    subscriptions_.push_back(bus_.subscribe(EventKind::BossPhaseChanged, [this](const GameEvent&) {
        if (boss_ == nullptr) return;
        const PhaseRow& p = *boss_->phase().row;
        keyColor_ = {p.keyLightColor.r, p.keyLightColor.g, p.keyLightColor.b, 255};
        keyScale_ = p.keyLightScale;
        if (!services_.settings.reducedMotion) flash_ = 2;
        if (services_.assets != nullptr && !p.backdropId.empty()) {
            if (const BackdropRow* bd = services_.content.backdrop(p.backdropId)) {
                backdropRow_ = bd;
                backdrop_ = std::make_unique<Backdrop>(*bd, *services_.assets);
            }
        }
    }));
    subscriptions_.push_back(bus_.subscribe(EventKind::BossDefeated, [this](const GameEvent&) {
        slowMoTicks_ = kSlowMoTicks;
        slowAcc_ = 0.0f;
        if (!services_.settings.reducedMotion) flash_ = 2;
    }));

    // Let the room settle a moment so the first frame already has motes and flames.
    for (int i = 0; i < 240; ++i) spawnAmbientMotes();
}

WorldSim::~WorldSim() = default;

Vec2 WorldSim::campfirePoint() const {
    for (const SpawnRow& s : room_->data().spawns)
        if (s.kind == SpawnKind::Campfire) return {s.x, s.y};
    // No fire here (an arena): stand on the floor inside the first door.
    for (const RoomLinkRow& l : room_->data().links) {
        if (l.edge != LinkEdge::Left && l.edge != LinkEdge::Right) continue;
        int tx = l.edge == LinkEdge::Left ? 1 : room_->tiles().width() - 2;
        int ty = l.spanFrom;
        while (ty < room_->tiles().height() && !room_->tiles().solid(tx, ty)) ++ty;
        float x = l.edge == LinkEdge::Left ? 6.0f : room_->pixelBounds().w - 42.0f;
        return {x, static_cast<float>(ty * Tilemap::kTile)};
    }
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

bool WorldSim::inputLocked() const {
    if (transition_.ticks >= 0 || respawnTicks_ >= 0 || rewardCard_ >= 0) return true;
    return boss_ != nullptr && boss_->inIntro();
}

void WorldSim::tick(const InputFrame& rawInput) {
    ++tick_;
    TickContext ctx = makeContext();
    float dt = tuning::kDt;

    // While a card, an intro or a door fade holds the screen, the hero
    // stands still (a door keeps the walk going so they stride through).
    InputFrame input = rawInput;
    if (inputLocked()) {
        InputFrame held;
        if (transition_.ticks >= 0) held.moveX = player_->facing == Facing::Right ? 1.0f : -1.0f;
        input = held;
    }

    // 1. Remember where everything was, for interpolated drawing.
    player_->storePrevious();
    for (auto& e : room_->entities()) e->storePrevious();

    hurtPulse_ = std::max(0.0f, hurtPulse_ - dt * 2.2f);
    if (flash_ > 0) --flash_;
    if (transition_.ticks >= 0) {
        ++transition_.ticks;
        fade_ = std::min(1.0f, static_cast<float>(transition_.ticks) / kDoorFadeTicks);
        if (transition_.ticks >= kDoorFadeTicks) {
            Transition t = transition_;
            transition_ = {};
            enterRoomByLink(t.toRoom, t.toLink);
            return;
        }
    } else if (respawnTicks_ < 0) {
        fade_ = std::max(0.0f, fade_ - 1.0f / kFadeTicks);
    }
    tickArena(rawInput);

    // 2. Hit-stop freezes the world; camera, shake and particles keep moving.
    //    The boss's defeat then plays at 0.4x for a moment.
    bool frozen = hitStop_.active();
    if (frozen) {
        hitStop_.tick();
    } else if (slowMoTicks_ > 0) {
        --slowMoTicks_;
        slowAcc_ += kSlowMoRate;
        if (slowAcc_ < 1.0f) frozen = true;
        else slowAcc_ -= 1.0f;
    }
    if (frozen) {
        player_->frozenTick();
        for (auto& e : room_->entities()) e->frozenTick();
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
    tickPickups();
    // 10. Bury the dead.
    room_->removeDead();
    // 11. Doors.
    if (player_->body.grounded && !player_->dead()) lastGround_ = player_->position();
    checkLinks();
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

void WorldSim::tickArena(const InputFrame& input) {
    if (rewardCard_ >= 0) {
        ++rewardCard_;
        bool dismiss = input.confirmPressed || input.attackPressed || input.jumpPressed;
        if ((rewardCard_ > kRewardCardMin && dismiss) || rewardCard_ > 600) rewardCard_ = -1;
    }
    if (boss_ == nullptr) return;
    const BossRow& row = boss_->row();
    // The hero has stepped well into the arena: the door seals behind them
    // and the boss is lowered on its strings.
    if (!boss_->engaged() && !player_->dead() && player_->body.grounded && player_->position().x > kGateTriggerX &&
        std::fabs(player_->position().x - boss_->position().x) > 80.0f) {
        setGate(true);
        bool first = !metBosses_.contains(row.id);
        metBosses_.insert(row.id);
        boss_->engage(first);
    }
    // After the first meeting the intro can be skipped.
    if (boss_->inIntro() && boss_->stateTicks() > 20 && (input.confirmPressed || input.attackPressed) &&
        boss_->introTicks() < row.introTicks)
        boss_->skipIntro();
    if (boss_->rewardReady() && !rewardSpawned_) {
        rewardSpawned_ = true;
        auto reward = std::make_unique<AbilityReward>(Vec2{boss_->position().x, boss_->position().y});
        room_->spawn(std::move(reward));
    }
}

void WorldSim::tickPickups() {
    if (player_->dead()) return;
    Rect hero = player_->bounds();
    for (auto& e : room_->entities()) {
        if (!e->alive()) continue;
        // Passing a campfire makes it the place to rise after a fall.
        if (e->kind() == Entity::Kind::Campfire && std::fabs(e->position().x - player_->position().x) < 28.0f &&
            std::fabs(e->position().y - player_->position().y) < 32.0f) {
            respawnRoom_ = roomId_;
            respawnAt_ = e->position();
        }
        if (e->kind() == Entity::Kind::Shade && e->bounds().overlaps(hero)) {
            auto& shade = static_cast<Shade&>(*e);
            player_->addShards(shade.shards());
            bus_.publish(ShadeRecovered{shade.shards(), shade.position()});
            particles_.shards(shade.position() + Vec2{0.0f, -20.0f}, 10, rng_);
            shade.collect();
            shade_.reset();
        } else if (e->kind() == Entity::Kind::Reward && e->bounds().overlaps(hero) &&
                   static_cast<AbilityReward&>(*e).age() > 40) {
            static_cast<AbilityReward&>(*e).collect();
            player_->abilities().grant(std::make_unique<Dash>());
            bus_.publish(AbilityGranted{static_cast<std::uint8_t>(AbilityId::Dash)});
            for (int i = 0; i < 16; ++i) particles_.flame(e->position() + Vec2{rng_.range(-8.0f, 8.0f), -14.0f}, rng_);
            if (boss_ != nullptr) {
                defeatedBosses_.insert(boss_->row().id);
                player_->addShards(boss_->row().shardReward);
            }
            setGate(false);
            rewardCard_ = 0;
            // The forest's own light comes back once the threads are gone.
            const RoomRow& row = room_->row();
            keyColor_ = {row.keyLightColor.r, row.keyLightColor.g, row.keyLightColor.b, 255};
            keyScale_ = 1.0f;
            if (services_.assets != nullptr) {
                backdropRow_ = services_.content.backdrop(row.backdropId);
                backdrop_ = std::make_unique<Backdrop>(*backdropRow_, *services_.assets);
            }
        }
    }
    bus_.dispatch();
}

void WorldSim::setGate(bool closed) {
    if (gateClosed_ == closed) return;
    gateClosed_ = closed;
    for (const RoomLinkRow& l : room_->data().links) {
        if (l.edge != LinkEdge::Left && l.edge != LinkEdge::Right) continue;
        int tx = l.edge == LinkEdge::Left ? 0 : room_->tiles().width() - 1;
        room_->tiles().setEdgeOpen(l.edge == LinkEdge::Right, l.spanFrom, l.spanTo, !closed);
        for (int y = l.spanFrom; y < l.spanTo; ++y) room_->tiles().setSolid(tx, y, closed);
    }
}

void WorldSim::checkLinks() {
    if (transition_.ticks >= 0 || player_->dead()) return;
    Vec2 p = player_->position();
    float w = room_->pixelBounds().w;
    int row = static_cast<int>(std::floor((p.y - 1.0f) / Tilemap::kTile));
    for (const RoomLinkRow& l : room_->data().links) {
        bool out = (l.edge == LinkEdge::Right && p.x > w - 4.0f) || (l.edge == LinkEdge::Left && p.x < 4.0f);
        if (!out || row < l.spanFrom || row >= l.spanTo) continue;
        transition_ = {0, l.targetRoomId, l.targetLinkId};
        return;
    }
}

void WorldSim::enterRoomByLink(const std::string& roomId, const std::string& linkId) {
    const RoomData* data = services_.content.room(roomId);
    for (const RoomLinkRow& l : data->links) {
        if (l.id != linkId) continue;
        // Land just inside the partner edge, on the floor below the opening.
        int tx = l.edge == LinkEdge::Left ? 0 : data->row.widthTiles - 1;
        int ty = l.spanTo;
        while (ty < data->row.heightTiles && data->tiles[static_cast<std::size_t>(ty)][static_cast<std::size_t>(tx)] != '#') ++ty;
        float x = l.edge == LinkEdge::Left ? 14.0f : static_cast<float>(data->row.widthTiles * Tilemap::kTile) - 14.0f;
        enterRoom(roomId, {x, static_cast<float>(ty * Tilemap::kTile)}, l.edge == LinkEdge::Left ? Facing::Right : Facing::Left);
        return;
    }
}

void WorldSim::enterRoom(const std::string& roomId, Vec2 feet, Facing facing) {
    roomId_ = roomId;
    room_ = roomFactory_.build(roomId_);
    particles_.clear();
    hitStop_.clear();
    slowMoTicks_ = 0;
    flash_ = 0;
    bindRoom();
    player_->teleport(feet);
    player_->facing = facing;
    player_->body.velocity = {};
    lastGround_ = feet;
    camera_.reset(player_->position(), room_->pixelBounds());
    for (int i = 0; i < 120; ++i) spawnAmbientMotes();
}

void WorldSim::bindRoom() {
    // Called after every room build: find the boss, restore the shade, and
    // take the light and backdrop the room asks for.
    boss_ = nullptr;
    gateClosed_ = false;
    rewardSpawned_ = false;
    for (auto& e : room_->entities()) {
        if (e->kind() != Entity::Kind::Boss) continue;
        auto* b = static_cast<Boss*>(e.get());
        if (defeatedBosses_.contains(b->row().id)) {
            b->vanish();
        } else {
            boss_ = b;
        }
    }
    room_->removeDead();
    if (shade_ && shade_->roomId == roomId_) {
        const AnimSet* heroAnims = services_.sprites != nullptr ? services_.sprites->find("hero") : nullptr;
        room_->spawn(std::make_unique<Shade>(shade_->at, shade_->shards, heroAnims));
    }
    const RoomRow& row = room_->row();
    keyColor_ = {row.keyLightColor.r, row.keyLightColor.g, row.keyLightColor.b, 255};
    keyScale_ = 1.0f;
    if (services_.assets != nullptr) {
        const BackdropRow* bd = services_.content.backdrop(row.backdropId);
        if (bd != backdropRow_) {
            backdropRow_ = bd;
            backdrop_ = std::make_unique<Backdrop>(*bd, *services_.assets);
        }
    }
}

void WorldSim::devEndPhase() {
    if (!services_.settings.devTools || boss_ == nullptr) return;
    TickContext ctx = makeContext();
    boss_->devEndPhase(ctx);
    bus_.dispatch();
}

void WorldSim::respawn() {
    // Rising at the last campfire resets the rooms, as resting would. The
    // Keping carried stay behind with the Bayang: at the arena door when the
    // fall was in an arena, else where the hero last stood.
    respawnTicks_ = -1;
    ++deaths_;
    if (player_->shards() > 0) {
        Vec2 at = lastGround_;
        if (room_->row().isArena) {
            for (const RoomLinkRow& l : room_->data().links) {
                if (l.edge != LinkEdge::Left && l.edge != LinkEdge::Right) continue;
                float x = l.edge == LinkEdge::Left ? 40.0f : room_->pixelBounds().w - 40.0f;
                int ty = l.spanTo;
                while (ty < room_->tiles().height() && !room_->tiles().solid(l.edge == LinkEdge::Left ? 1 : room_->tiles().width() - 2, ty)) ++ty;
                at = {x, static_cast<float>(ty * Tilemap::kTile)};
                break;
            }
        }
        shade_ = ShadeMark{roomId_, at, player_->shards()};
        player_->addShards(-player_->shards());
    }
    enterRoom(respawnRoom_, respawnAt_ + Vec2{18.0f, 0.0f}, Facing::Right);
    player_->spawnAt(respawnAt_ + Vec2{18.0f, 0.0f}, Facing::Right);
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
    Color key{keyColor_.r, keyColor_.g, keyColor_.b, 255};
    auto keyA = [&](float a) { return static_cast<unsigned char>(std::clamp(a * keyScale_, 0.0f, 255.0f)); };
    BeginBlendMode(BLEND_ADDITIVE);
    if (shafts_ != nullptr) {
        float sx = roundPx(static_cast<float>(row.keyLightX) - origin.x * 0.35f);
        DrawTextureEx(*shafts_, {sx - 40.0f, -origin.y * 0.15f - 10.0f}, 0.0f, 1.0f, Color{key.r, key.g, key.b, keyA(26.0f)});
    }
    if (glow_ != nullptr) {
        float r = static_cast<float>(row.keyLightRadius);
        Vector2 at{static_cast<float>(row.keyLightX) - origin.x * 0.1f - r, static_cast<float>(row.keyLightY) - origin.y * 0.1f - r};
        DrawTextureEx(*glow_, at, 0.0f, 2.0f * r / static_cast<float>(glow_->width), Color{key.r, key.g, key.b, keyA(40.0f)});
    }
    EndBlendMode();
    if (boss_ != nullptr) boss_->drawBackground(rc);

    // Play layer: tiles through the area palette (never brighter than level 5).
    if (tileSheet_ != nullptr) {
        shader_.apply({.palette = true, .paletteGain = 1.25f, .maxLevel = 5.0f});
        room_->tiles().draw(*tileSheet_, origin, kViewW, kViewH);
        shader_.reset();
        if (const AreaRow* area = services_.content.area(row.areaId)) {
            auto lvl = [&](int i) {
                const Color8& c = area->palette[static_cast<std::size_t>(i)];
                return Color{c.r, c.g, c.b, 255};
            };
            room_->tiles().drawGrass(origin, kViewW, kViewH, lvl(2), lvl(4));
        }
        // Ferns sit back in the fog: mapped to the mid levels, then washed
        // toward the fog colour so they never read as black cut-outs.
        palette::Rgba fog = backdrop_ ? palette::Rgba{backdrop_->row().fogColor.r, backdrop_->row().fogColor.g,
                                                      backdrop_->row().fogColor.b, 255}
                                      : palette::Mist;
        shader_.apply({.palette = true, .mix = 0.42f, .mixColor = fog, .paletteGain = 2.4f, .maxLevel = 5.0f});
        room_->tiles().drawDecor(*tileSheet_, origin, false);
        shader_.reset();
    }
    drawGate(origin);
    for (const auto& e : room_->entities())
        if (e->kind() != Entity::Kind::Enemy) e->draw(rc);
    for (const auto& e : room_->entities())
        if (e->kind() == Entity::Kind::Enemy) e->draw(rc);
    player_->draw(rc);
    if (boss_ != nullptr) boss_->drawEffects(rc);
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
    // One 2 tick lamp flash when a string snaps (off with reduced motion).
    if (flash_ > 0) DrawRectangle(0, 0, kViewW, kViewH, rgba(palette::Lamp, 0.3f));
}

void WorldSim::drawGate(Vec2 origin) const {
    // A sealed arena door is strung shut with the same crimson thread the
    // boss hangs from; it frays away when the door opens again.
    if (!gateClosed_) return;
    for (const RoomLinkRow& l : room_->data().links) {
        if (l.edge != LinkEdge::Left && l.edge != LinkEdge::Right) continue;
        float x0 = l.edge == LinkEdge::Left ? 0.0f : room_->pixelBounds().w - 16.0f;
        float top = static_cast<float>(l.spanFrom * Tilemap::kTile), bottom = static_cast<float>(l.spanTo * Tilemap::kTile);
        int sx = static_cast<int>(roundPx(x0 - origin.x));
        int y0 = static_cast<int>(roundPx(top - origin.y)), y1 = static_cast<int>(roundPx(bottom - origin.y));
        DrawRectangle(sx, y0, 16, y1 - y0, rgba(palette::Ink, 0.75f));
        for (int i = 0; i < 4; ++i) {
            int x = sx + 2 + i * 4;
            float sway = std::sin(static_cast<float>(tick_) * 0.03f + static_cast<float>(i)) * 1.0f;
            DrawLineV({static_cast<float>(x) + sway, static_cast<float>(y0)}, {static_cast<float>(x), static_cast<float>(y1)},
                      rgba(palette::Crimson));
            DrawLineV({static_cast<float>(x) - 1.0f + sway, static_cast<float>(y0)}, {static_cast<float>(x) - 1.0f, static_cast<float>(y1)},
                      rgba(palette::CrimsonHi, 0.4f));
        }
        for (int y = y0 + 6; y < y1; y += 12) DrawLine(sx, y, sx + 16, y + 3, rgba(palette::Crimson, 0.8f));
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
