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
#include "entities/Pickup.hpp"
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
constexpr int kRestRefresh = 40;      // ticks into a rest when the room is rebuilt and saved
constexpr int kRestMin = 80;          // a rest cannot be left before this
constexpr int kHazardFade = 22;       // thorns: fade out, put back on safe ground, fade in
constexpr int kNoticeTicks = 260;
constexpr float kReach = 26.0f;       // how close the hero must stand to use a fire or the stall

// Which campfire room holds a spawn id, for starting from a save.
const RoomData* roomWithSpawn(const ContentDb& db, const std::string& spawnId, const SpawnRow** spawn) {
    for (const auto& [id, room] : db.rooms())
        for (const SpawnRow& s : room.spawns)
            if (s.id == spawnId) {
                *spawn = &s;
                return &room;
            }
    return nullptr;
}

const char* plannedAreaName(const std::string& roomId) {
    if (roomId.rfind("room.mire", 0) == 0) return "Rawa Busuk";
    if (roomId.rfind("room.crypt", 0) == 0) return "Makam dan Katedral";
    if (roomId.rfind("room.spire", 0) == 0) return "Menara Dalang";
    return "wilayah berikutnya";
}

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

WorldSim::WorldSim(Services services, const std::string& roomId, const SaveData* save, const std::string& viaLink)
    : services_(services),
      roomId_(roomId),
      attacks_(services.content),
      entityFactory_(services.content, attacks_, services.sprites),
      roomFactory_(services.content, entityFactory_) {
    particles_.clear();
    // A save starts at its campfire; the room is the one that holds it.
    const SpawnRow* startFire = nullptr;
    if (save != nullptr) {
        progress_ = *save;
        if (const RoomData* r = roomWithSpawn(services_.content, save->lastCampfireId, &startFire)) roomId_ = r->row.id;
        else startFire = nullptr;
        deaths_ = save->deaths;
        for (const SaveFlag& f : save->flags)
            if (f.kind == FlagKind::BossDefeated) defeatedBosses_.insert(f.contentId), metBosses_.insert(f.contentId);
        if (save->shade) shade_ = ShadeMark{save->shade->roomId, {save->shade->x, save->shade->y}, save->shade->shards};
    }
    room_ = roomFactory_.build(roomId_);
    bindRoom();
    const AnimSet* heroAnims = services_.sprites != nullptr ? services_.sprites->find("hero") : nullptr;
    player_ = std::make_unique<Player>(attacks_, heroAnims);
    player_->setId(EntityId{1});
    auto controller = std::make_unique<PlayerController>();
    playerController_ = controller.get();
    player_->setController(std::move(controller));
    Vec2 fire = startFire != nullptr ? Vec2{startFire->x, startFire->y} : campfirePoint();
    player_->spawnAt(fire + Vec2{18.0f, 0.0f}, Facing::Right);
    respawnRoom_ = roomId_;
    respawnAt_ = fire;
    if (save != nullptr) {
        for (const SaveFlag& f : save->flags)
            if (f.kind == FlagKind::Ability) grantAbility(f.contentId);
        player_->setShards(save->shards);
        player_->setEmber(save->ember);
    } else {
        for (const SpawnRow& s : room_->data().spawns)
            if (s.kind == SpawnKind::Campfire) {
                progress_.lastCampfireId = s.id;
                break;
            }
    }
    for (const auto& [id, ability] : services_.content.abilities())
        if (ability.starting) grantAbility(id);
    if (!viaLink.empty()) {
        // Tests and dev captures walk in through a door instead.
        for (const RoomLinkRow& l : room_->data().links) {
            if (l.id != viaLink) continue;
            int tx = l.edge == LinkEdge::Left ? 0 : room_->tiles().width() - 1;
            int ty = l.spanTo;
            while (ty < room_->tiles().height() && !room_->tiles().solid(tx, ty)) ++ty;
            float x = l.edge == LinkEdge::Left ? 14.0f : room_->pixelBounds().w - 14.0f;
            player_->spawnAt({x, static_cast<float>(ty * Tilemap::kTile)}, l.edge == LinkEdge::Left ? Facing::Right : Facing::Left);
        }
    }
    lastGround_ = player_->position();
    camera_.reset(player_->position(), room_->pixelBounds());
    markVisited();

    if (services_.assets != nullptr) {
        AssetCache& assets = *services_.assets;
        const RoomRow& row = room_->row();
        backdropRow_ = services_.content.backdrop(row.backdropId);
        backdrop_ = std::make_unique<Backdrop>(*backdropRow_, assets);
        tileSheet_ = assets.texture("assets/tiles/gothicvania-swamp/Evironment/tileset.png");
        ledgeSheet_ = assets.texture("assets/tiles/gothicvania-church/ENVIRONMENT/tileset.png");
        assetsForProps_ = &assets;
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
    if (transition_.ticks >= 0 || respawnTicks_ >= 0 || rewardCard_ >= 0 || restTicks_ >= 0 || hazardTicks_ >= 0) return true;
    return boss_ != nullptr && boss_->inIntro();
}

void WorldSim::tick(const InputFrame& rawInput) {
    ++tick_;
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
    } else if (hazardTicks_ >= 0) {
        // Thorns: fade out, put the hero back on the last safe ground, fade in.
        ++hazardTicks_;
        if (hazardTicks_ <= kHazardFade) fade_ = static_cast<float>(hazardTicks_) / kHazardFade;
        if (hazardTicks_ == kHazardFade) {
            player_->teleport(lastGround_);
            player_->body.velocity = {};
            camera_.reset(player_->position(), room_->pixelBounds());
        }
        if (hazardTicks_ > kHazardFade) fade_ = std::max(0.0f, 1.0f - static_cast<float>(hazardTicks_ - kHazardFade) / kHazardFade);
        if (hazardTicks_ >= 2 * kHazardFade) hazardTicks_ = -1;
    } else if (respawnTicks_ < 0) {
        fade_ = std::max(0.0f, fade_ - 1.0f / kFadeTicks);
    }
    if (notice_.ticks >= 0 && ++notice_.ticks > kNoticeTicks) notice_.ticks = -1;
    tickArena(rawInput);
    tickRest(rawInput);
    // Built after the rest step: resting rebuilds the room, and the context
    // holds a reference to the room's tiles.
    TickContext ctx = makeContext();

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
        camera_.tick(*player_, room_->pixelBounds(), dt, cameraHint());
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
    // 6. Hazards in the tile grid (thorns).
    tickHazards(ctx);
    // 7. Hits, hero first.
    combat_.resolve(*player_, room_->entities(), ctx);
    // 9. Deliver this tick's events.
    bus_.dispatch();
    // Timers and animation advance after combat has read this tick's windows.
    player_->settle(ctx);
    for (auto& e : room_->entities()) e->settle(ctx);
    tickPickups();
    tickInteractions(input);
    // 10. Bury the dead.
    room_->removeDead();
    // 11. Doors.
    if (player_->body.grounded && !player_->dead() && safeGround()) lastGround_ = player_->position();
    // A false wall thins while the hero stands inside it.
    if (room_->tiles().hasFalseWalls()) {
        Rect b = player_->bounds();
        bool inside = false;
        for (int y = static_cast<int>(b.top()) / Tilemap::kTile; y <= static_cast<int>(b.bottom() - 1.0f) / Tilemap::kTile; ++y)
            for (int x = static_cast<int>(b.left()) / Tilemap::kTile; x <= static_cast<int>(b.right() - 1.0f) / Tilemap::kTile; ++x)
                inside = inside || room_->tiles().cell(x, y) == Tilemap::Cell::False;
        falseReveal_ = std::clamp(falseReveal_ + (inside ? 0.06f : -0.03f), 0.0f, 1.0f);
        room_->tiles().setFalseReveal(falseReveal_);
    }
    checkLinks();
    // 12. Camera and ambience.
    camera_.tick(*player_, room_->pixelBounds(), dt, cameraHint());
    particles_.tick(dt);
    if (backdrop_) backdrop_->tick(dt);
    spawnAmbientMotes();
    ambience_.tick(dt, player_->position(), player_->body.velocity.x, services_.settings.reducedMotion);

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
    // The strings creak as the puppet is let down: once as it starts, once
    // halfway, timed from the intro so sound and motion stay together.
    if (boss_->inIntro() && (boss_->stateTicks() == 1 || boss_->stateTicks() == boss_->lowerTicks() / 2))
        bus_.publish(WorldCue{WorldCue::Kind::StringStrain, boss_->position() + Vec2{0.0f, -80.0f}});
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
            for (int i = 0; i < 16; ++i) particles_.flame(e->position() + Vec2{rng_.range(-8.0f, 8.0f), -14.0f}, rng_);
            if (boss_ != nullptr) {
                defeatedBosses_.insert(boss_->row().id);
                progress_.set(FlagKind::BossDefeated, boss_->row().id);
                player_->addShards(boss_->row().shardReward);
                if (!boss_->row().rewardAbilityId.empty()) {
                    grantAbility(boss_->row().rewardAbilityId);
                    progress_.set(FlagKind::Ability, boss_->row().rewardAbilityId);
                    lastRewardAbility_ = boss_->row().rewardAbilityId;
                }
            }
            saveRequested_ = true;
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
        } else if (e->kind() == Entity::Kind::Pickup && e->bounds().overlaps(hero)) {
            auto& item = static_cast<Pickup&>(*e);
            const PickupRow& row = item.row();
            item.take();
            progress_.set(FlagKind::PickupTaken, item.spawnId());
            if (row.kind == PickupKind::Shards) {
                player_->addShards(row.amount);
                particles_.shards(item.position() + Vec2{0.0f, -10.0f}, 8, rng_);
                showNotice(row.nameId + " · +" + std::to_string(row.amount) + " Keping");
            } else {
                progress_.set(FlagKind::CharmOwned, row.id);
                for (int i = 0; i < 12; ++i) particles_.flame(item.position() + Vec2{rng_.range(-6.0f, 6.0f), -16.0f}, rng_);
                showNotice(row.nameId + " ditemukan · jimat belum bisa dipakai di demo ini");
            }
            bus_.publish(PickupCollected{row.kind == PickupKind::Shards ? row.amount : 0, row.kind == PickupKind::Charm, item.position()});
            saveRequested_ = true;
        }
    }
    bus_.dispatch();
}

void WorldSim::grantAbility(const std::string& abilityId) {
    const AbilityRow* row = services_.content.ability(abilityId);
    if (row == nullptr) return;
    // Only Lesat exists in this build; the other two are planned with their areas.
    // Granting an ability the hero already has is a no-op.
    if (row->classKey == "dash" && !player_->abilities().has(AbilityId::Dash)) {
        player_->abilities().grant(std::make_unique<Dash>());
        bus_.publish(AbilityGranted{static_cast<std::uint8_t>(AbilityId::Dash)});
    }
}

void WorldSim::markVisited() {
    progress_.set(FlagKind::RoomVisited, roomId_);
}

bool WorldSim::safeGround() const {
    // Never remember a spot right beside thorns as the place to put the
    // hero back after they fall in.
    const Tilemap& t = room_->tiles();
    int row = static_cast<int>(std::floor((player_->position().y - 1.0f) / Tilemap::kTile));
    int col = static_cast<int>(std::floor(player_->position().x / Tilemap::kTile));
    for (int dx = -2; dx <= 2; ++dx)
        if (t.thorn(col + dx, row) || t.thorn(col + dx, row + 1)) return false;
    return true;
}

void WorldSim::tickHazards(TickContext& ctx) {
    if (hazardTicks_ >= 0 || player_->dead() || player_->resting()) return;
    if (!room_->tiles().touchesThorns(player_->bounds())) return;
    player_->takeHazardDamage(ctx);
    bus_.dispatch();
    if (!player_->dead()) hazardTicks_ = 0;
}

void WorldSim::beginRest(Campfire& fire) {
    restTicks_ = 0;
    player_->facing = fire.position().x >= player_->position().x ? Facing::Right : Facing::Left;
    player_->rest();
    fire.setStoked(true);
    bus_.publish(WorldCue{WorldCue::Kind::CampfireLit, fire.position()});
    progress_.lastCampfireId = fire.spawnId();
    respawnRoom_ = roomId_;
    respawnAt_ = fire.position();
}

void WorldSim::tickRest(const InputFrame& input) {
    if (restTicks_ < 0) return;
    ++restTicks_;
    if (restTicks_ == kRestRefresh) {
        // Resting brings the room's monsters back, as rising after a fall does.
        Vec2 at = player_->position();
        Facing facing = player_->facing;
        room_ = roomFactory_.build(roomId_);
        bindRoom();
        player_->teleport(at);
        player_->facing = facing;
        for (auto& e : room_->entities())
            if (e->kind() == Entity::Kind::Campfire && static_cast<Campfire&>(*e).spawnId() == progress_.lastCampfireId)
                static_cast<Campfire&>(*e).setStoked(true);
        bus_.publish(CampfireRested{respawnAt_});
        bus_.dispatch();
        saveRequested_ = true;
    }
    bool leave = input.jumpPressed || input.attackPressed || input.confirmPressed || input.dashPressed || input.backPressed ||
                 std::fabs(input.moveX) > 0.5f || input.downPressed;
    if (restTicks_ > kRestMin && leave) {
        restTicks_ = -1;
        player_->rise();
        for (auto& e : room_->entities())
            if (e->kind() == Entity::Kind::Campfire) static_cast<Campfire&>(*e).setStoked(false);
    }
}

void WorldSim::tickInteractions(const InputFrame& input) {
    prompt_.reset();
    if (player_->dead() || inputLocked() || !player_->body.grounded) return;
    Vec2 p = player_->position();
    for (auto& e : room_->entities()) {
        if (!e->alive()) continue;
        Vec2 d = e->position() - p;
        if (std::fabs(d.y) > 24.0f) continue;
        if (e->kind() == Entity::Kind::Campfire && std::fabs(d.x) < kReach + 8.0f) {
            if (enemyNear(120.0f)) {
                prompt_ = Prompt{"Tidak bisa istirahat, ada musuh", e->position() + Vec2{0.0f, -62.0f}, false};
                return;
            }
            prompt_ = Prompt{"Istirahat", e->position() + Vec2{0.0f, -62.0f}, true};
            if (input.upPressed) beginRest(static_cast<Campfire&>(*e));
            return;
        }
        if (e->kind() == Entity::Kind::Shop && std::fabs(d.x) < kReach + 10.0f) {
            auto& stall = static_cast<Stall&>(*e);
            Vec2 at = e->position() + Vec2{0.0f, -68.0f};
            if (progress_.has(FlagKind::RoomMapped, "room.wood_01")) {
                stall.setSold(true);
                prompt_ = Prompt{"Kotak kejujuran · peta sudah dibeli", at, false};
                return;
            }
            prompt_ = Prompt{"Beli Peta Hutan Kelam · " + std::to_string(Stall::kMapPrice) + " Keping", at, true};
            if (input.upPressed) {
                if (player_->shards() < Stall::kMapPrice) {
                    showNotice("Keping kurang · peta ini " + std::to_string(Stall::kMapPrice) + " Keping");
                    bus_.publish(WorldCue{WorldCue::Kind::Denied, stall.position()});
                } else {
                    player_->addShards(-Stall::kMapPrice);
                    for (const auto& [id, room] : services_.content.rooms())
                        if (room.row.areaId == "area.gloomwood") progress_.set(FlagKind::RoomMapped, id);
                    stall.setSold(true);
                    particles_.shards(stall.position() + Vec2{-14.0f, -26.0f}, 6, rng_);
                    showNotice("Peta Hutan Kelam dibeli · lihat di Peta");
                    bus_.publish(WorldCue{WorldCue::Kind::Purchase, stall.position()});
                    saveRequested_ = true;
                }
            }
            return;
        }
    }
    // Sealed ways on: say what they need, plainly, instead of a dead door.
    for (const RoomLinkRow& l : room_->data().links) {
        if (!l.sealed) continue;
        Rect r = sealRect(l);
        if (p.x < r.left() - 40.0f || p.x > r.right() + 40.0f || std::fabs(p.y - r.bottom()) > 80.0f) continue;
        prompt_ = Prompt{sealHint(l), Vec2{r.center().x, std::min(r.top() - 12.0f, p.y - 62.0f)}, false};
        return;
    }
}

std::string WorldSim::sealHint(const RoomLinkRow& l) const {
    std::string area = plannedAreaName(l.targetRoomId);
    std::string need;
    if (!l.requiredAbilityId.empty()) {
        const AbilityRow* a = services_.content.ability(l.requiredAbilityId);
        bool has = a != nullptr && a->classKey == "dash" && player_->abilities().has(AbilityId::Dash);
        if (!has && a != nullptr) need = a->nameId;
    }
    if (l.requiredBosses > static_cast<int>(defeatedBosses_.size()))
        need = (need.empty() ? "" : need + " dan ") + std::to_string(l.requiredBosses) + " dalang kalah";
    if (!need.empty()) return "Jalan ke " + area + " · butuh " + need;
    return area + " belum dibuka di demo ini";
}

Rect WorldSim::sealRect(const RoomLinkRow& l) const {
    // Where a sealed way is drawn: a gate on the floor for a door, a covered
    // shaft in the floor for a bottom exit.
    const Tilemap& t = room_->tiles();
    float x0 = static_cast<float>(l.spanFrom * Tilemap::kTile), x1 = static_cast<float>(l.spanTo * Tilemap::kTile);
    int mid = (l.spanFrom + l.spanTo) / 2;
    int ty = 0;
    while (ty < t.height() && !t.solid(mid, ty)) ++ty;
    float floor = static_cast<float>(ty * Tilemap::kTile);
    if (l.edge == LinkEdge::Door) return {x0, floor - 112.0f, x1 - x0, 112.0f};
    return {x0, floor, x1 - x0, room_->pixelBounds().bottom() - floor};
}

void WorldSim::setGate(bool closed) {
    if (gateClosed_ == closed) return;
    gateClosed_ = closed;
    for (const RoomLinkRow& l : room_->data().links) {
        if (l.edge != LinkEdge::Left && l.edge != LinkEdge::Right) continue;
        int tx = l.edge == LinkEdge::Left ? 0 : room_->tiles().width() - 1;
        room_->tiles().setEdgeOpen(l.edge == LinkEdge::Right, l.spanFrom, l.spanTo, !closed);
        for (int y = l.spanFrom; y < l.spanTo; ++y) room_->tiles().setSolid(tx, y, closed);
        Vec2 at{static_cast<float>(tx * Tilemap::kTile), static_cast<float>(l.spanTo * Tilemap::kTile)};
        bus_.publish(WorldCue{closed ? WorldCue::Kind::GateSealed : WorldCue::Kind::GateOpened, at});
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
        while (ty < data->row.heightTiles && !solidTile(data->tiles[static_cast<std::size_t>(ty)][static_cast<std::size_t>(tx)])) ++ty;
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
    hazardTicks_ = -1;
    falseReveal_ = 0.0f;
    markVisited();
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
    // Pickups taken in this save stay taken; the stall remembers its sale.
    for (auto& e : room_->entities()) {
        if (e->kind() == Entity::Kind::Pickup && progress_.has(FlagKind::PickupTaken, static_cast<Pickup&>(*e).spawnId()))
            static_cast<Pickup&>(*e).take();
        if (e->kind() == Entity::Kind::Shop) static_cast<Stall&>(*e).setSold(progress_.has(FlagKind::RoomMapped, "room.wood_01"));
    }
    room_->removeDead();
    {
        // Seeded by the room, so a room's fireflies and threads start the same way each visit.
        std::uint32_t seed = 2166136261u;
        for (char ch : roomId_) seed = (seed ^ static_cast<unsigned char>(ch)) * 16777619u;
        ambience_.reset(room_->data(), services_.content.area(room_->row().areaId), seed);
    }
    if (shade_ && shade_->roomId == roomId_) {
        const AnimSet* heroAnims = services_.sprites != nullptr ? services_.sprites->find("hero") : nullptr;
        room_->spawn(std::make_unique<Shade>(shade_->at, shade_->shards, heroAnims));
    }
    const RoomRow& row = room_->row();
    keyColor_ = {row.keyLightColor.r, row.keyLightColor.g, row.keyLightColor.b, 255};
    keyScale_ = 1.0f;
    if (services_.assets != nullptr) {
        // The palette follows the area: walking out of the camp into the
        // forest swaps the warm ember ramp for the cold gloomwood one.
        if (const AreaRow* area = services_.content.area(row.areaId)) shader_.setLut(buildLut(*services_.assets, *area));
        const BackdropRow* bd = services_.content.backdrop(row.backdropId);
        if (bd != backdropRow_) {
            backdropRow_ = bd;
            backdrop_ = std::make_unique<Backdrop>(*bd, *services_.assets);
        }
    }
}

SaveData WorldSim::snapshot() const {
    SaveData d = progress_;
    d.formatVersion = kSaveFormatVersion;
    d.playTimeMs = progress_.playTimeMs + static_cast<int>(tick_ * 1000u / 120u);
    d.hpMax = player_->health.max;
    d.hp = player_->health.current;
    d.emberMax = player_->emberMax();
    d.ember = player_->ember();
    d.shards = player_->shards();
    d.deaths = deaths_;
    d.shade.reset();
    if (shade_) d.shade = SaveShade{shade_->roomId, shade_->at.x, shade_->at.y, shade_->shards};
    // Completion as the slot card shows it: rooms seen, bosses down, powers held.
    int rooms = static_cast<int>(services_.content.rooms().size()) + static_cast<int>(services_.content.plannedRooms().size());
    int done = d.count(FlagKind::RoomVisited) * 60 / std::max(1, rooms) + d.count(FlagKind::BossDefeated) * 10 +
               d.count(FlagKind::Ability) * 5 + d.count(FlagKind::CharmOwned) * 2;
    d.completionPct = std::min(100, done);
    return d;
}

void WorldSim::devWarpRight() {
    if (!services_.settings.devTools || inputLocked()) return;
    for (const RoomLinkRow& l : room_->data().links)
        if (l.edge == LinkEdge::Right && !l.sealed) {
            transition_ = {0, l.targetRoomId, l.targetLinkId};
            return;
        }
}

void WorldSim::devToCampfire() {
    if (!services_.settings.devTools || inputLocked()) return;
    for (const auto& e : room_->entities())
        if (e->kind() == Entity::Kind::Campfire) {
            player_->teleport(e->position() + Vec2{-14.0f, 0.0f});
            return;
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

Vec2 WorldSim::cameraHint() const {
    Vec2 feet = player_->position();
    for (const CameraHintRow& h : room_->data().cameraHints)
        if (h.zone.contains(feet)) return h.look;
    return {};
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
    const AreaRow* areaRow = services_.content.area(room_->row().areaId);
    Color deep{0x0E, 0x14, 0x2F, 255};
    if (areaRow != nullptr) deep = Color{areaRow->palette[1].r, areaRow->palette[1].g, areaRow->palette[1].b, 255};
    ClearBackground(deep);
    // The painted layers are anchored to the room's floor, so a tall room
    // and a short one frame the trees the same way at ground level.
    Vec2 bgCam{origin.x, origin.y - (room_->pixelBounds().h - 384.0f)};
    shader_.begin();
    if (backdrop_) backdrop_->drawBehind(bgCam, kViewW, kViewH, shader_);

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
    // Each room's own cast over the shared painting: a colder glade, a
    // greener hollow, the arena's ember. Multiplied, so darks stay dark.
    if (row.backdropTint.r != 255 || row.backdropTint.g != 255 || row.backdropTint.b != 255) {
        BeginBlendMode(BLEND_MULTIPLIED);
        DrawRectangle(0, 0, kViewW, kViewH, Color{row.backdropTint.r, row.backdropTint.g, row.backdropTint.b, 255});
        EndBlendMode();
    }
    drawLandmarks(origin);
    ambience_.drawBack(origin, kViewW, kViewH);
    if (boss_ != nullptr) boss_->drawBackground(rc);

    // Play layer: tiles through the area palette (never brighter than level 5).
    if (tileSheet_ != nullptr) {
        const AreaRow* area = services_.content.area(row.areaId);
        auto lvl = [&](int i, float a = 1.0f) {
            if (area == nullptr) return Color{0x20, 0x24, 0x38, static_cast<unsigned char>(255.0f * a)};
            const Color8& c = area->palette[static_cast<std::size_t>(i)];
            return Color{c.r, c.g, c.b, static_cast<unsigned char>(255.0f * a)};
        };
        Tilemap& tiles = room_->tiles();
        // Behind the play layer: the shadow of every thorn gully and the
        // chains the stone ledges hang from.
        tiles.drawPitShade(origin, kViewW, kViewH, lvl(0, 0.85f));
        tiles.drawLedgeChains(origin, kViewW, kViewH, lvl(1), lvl(3));
        shader_.apply({.palette = true, .paletteGain = 1.25f, .maxLevel = 5.0f});
        tiles.draw(*tileSheet_, origin, kViewW, kViewH);
        if (ledgeSheet_ != nullptr) tiles.drawLedges(*ledgeSheet_, origin, kViewW, kViewH);
        shader_.reset();
        tiles.drawDeepDetail(origin, kViewW, kViewH, lvl(3, 0.35f), lvl(5, 0.35f), lvl(0, 0.8f), lvl(6, 0.18f));
        tiles.drawGroundDetail(origin, kViewW, kViewH, lvl(2), lvl(4), lvl(1));
        tiles.drawEarthFade(origin, kViewW, kViewH, lvl(0), lvl(2));
        tiles.drawUndersides(origin, kViewW, kViewH, lvl(0), lvl(2));
        tiles.drawEarthFaces(origin, kViewW, kViewH, lvl(0), lvl(1), lvl(3), lvl(5), lvl(2), lvl(4), Color{0x2e, 0x3a, 0x2a, 255},
                             lvl(2));
        tiles.drawLedgeShade(origin, kViewW, kViewH, lvl(0), lvl(2));
        // Cut stone keeps its own warm grey, set apart from the area's
        // earth in hue, so the two materials read apart under any palette.
        tiles.drawStone(origin, kViewW, kViewH, Color{0x0f, 0x0e, 0x0d, 255}, Color{0x1f, 0x1d, 0x1b, 255}, Color{0x4a, 0x47, 0x40, 255},
                        Color{0x3f, 0x3c, 0x36, 255}, Color{0x66, 0x62, 0x58, 255}, Color{0x2e, 0x2c, 0x28, 255}, Color{0x3a, 0x47, 0x30, 255});
        tiles.drawGrass(origin, kViewW, kViewH, lvl(2), lvl(4));
        // Logs keep the warm red-brown of the trunks in the backdrop.
        tiles.drawLogs(origin, kViewW, kViewH, Color{0x1c, 0x0f, 0x10, 255}, Color{0x55, 0x26, 0x1c, 255},
                       Color{0x7a, 0x3a, 0x26, 255}, Color{0x9c, 0x6a, 0x44, 255}, Color{0x3e, 0x4a, 0x34, 255});
        tiles.drawThorns(origin, kViewW, kViewH, lvl(0), lvl(5), rgba(palette::Crimson));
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
    drawSeals(origin);
    drawProps(origin);
    for (const auto& e : room_->entities()) {
        if (e->kind() == Entity::Kind::Enemy) continue;
        // A pickup behind a false wall shows only once the wall is found.
        if (e->kind() == Entity::Kind::Pickup && room_->tiles().falseAt(e->position() + Vec2{0.0f, -8.0f}) &&
            room_->tiles().falseReveal() < 0.35f)
            continue;
        e->draw(rc);
    }
    for (const auto& e : room_->entities())
        if (e->kind() == Entity::Kind::Enemy) e->draw(rc);
    player_->draw(rc);
    if (tileSheet_ != nullptr && room_->tiles().hasFalseWalls()) {
        // False walls cover whatever is behind them, the hero included,
        // thinning while the hero stands inside.
        shader_.apply({.palette = true, .paletteGain = 1.25f, .maxLevel = 5.0f});
        room_->tiles().draw(*tileSheet_, origin, kViewW, kViewH, true);
        shader_.reset();
    }
    if (boss_ != nullptr) boss_->drawEffects(rc);
    if (tileSheet_ != nullptr) {
        shader_.apply({.palette = true, .paletteGain = 1.0f, .maxLevel = 3.0f});
        room_->tiles().drawDecor(*tileSheet_, origin, true);
        shader_.reset();
    }
    particles_.draw(origin, alpha, shader_, false);
    ambience_.drawFront(origin, kViewW, kViewH);

    // Point lights: the campfire glow, flickering.
    BeginBlendMode(BLEND_ADDITIVE);
    particles_.draw(origin, alpha, shader_, true);
    ambience_.drawGlow(origin, kViewW, kViewH);
    if (glow_ != nullptr) {
        for (const auto& e : room_->entities()) {
            if (e->kind() != Entity::Kind::Campfire) continue;
            const auto& fire = static_cast<const Campfire&>(*e);
            Vec2 at = fire.renderPosition(alpha) - origin;
            float r = (fire.stoked() ? 96.0f : 70.0f) * fire.flicker();
            DrawTextureEx(*glow_, {roundPx(at.x - r), roundPx(at.y - 8.0f - r)}, 0.0f, 2.0f * r / static_cast<float>(glow_->width),
                          rgba(palette::Ember, 0.32f));
            float r2 = 22.0f * fire.flicker();
            DrawTextureEx(*glow_, {roundPx(at.x - r2), roundPx(at.y - 8.0f - r2)}, 0.0f, 2.0f * r2 / static_cast<float>(glow_->width),
                          rgba(palette::Lamp, 0.35f));
        }
        for (const auto& e : room_->entities()) {
            if (e->kind() == Entity::Kind::Shop) {
                Vec2 l = static_cast<const Stall&>(*e).lantern() - origin;
                DrawTextureEx(*glow_, {roundPx(l.x - 26.0f), roundPx(l.y - 26.0f)}, 0.0f, 52.0f / static_cast<float>(glow_->width),
                              rgba(palette::Ember, 0.28f));
            }
            if (e->kind() == Entity::Kind::Pickup) {
                const auto& item = static_cast<const Pickup&>(*e);
                // Behind a false wall it stays dark until the wall is found.
                float hidden = room_->tiles().falseAt(item.position() + Vec2{0.0f, -8.0f}) ? 1.0f - room_->tiles().falseReveal() : 0.0f;
                if (hidden > 0.9f) continue;
                Vec2 l = item.renderPosition(alpha) - origin + Vec2{0.0f, -12.0f};
                float r = 16.0f * item.glow() * (1.0f - hidden);
                DrawTextureEx(*glow_, {roundPx(l.x - r), roundPx(l.y - r)}, 0.0f, 2.0f * r / static_cast<float>(glow_->width),
                              rgba(item.row().kind == PickupKind::Charm ? palette::Ember : palette::Coin, 0.35f));
            }
        }
        for (const PropRow& prop : room_->data().props) {
            if (prop.kind == "lantern") {
                Vec2 l = Vec2{prop.x, prop.y - 34.0f} - origin;
                DrawTextureEx(*glow_, {roundPx(l.x - 30.0f), roundPx(l.y - 30.0f)}, 0.0f, 60.0f / static_cast<float>(glow_->width),
                              rgba(palette::Ember, 0.3f));
            } else if (prop.kind == "lamp_post") {
                // The lamp itself, then a flattened pool of light on the ground.
                float f = prop.flip ? -1.0f : 1.0f;
                Vec2 l = Vec2{prop.x + 12.0f * f, prop.y - 59.0f} - origin;
                DrawTextureEx(*glow_, {roundPx(l.x - 36.0f), roundPx(l.y - 36.0f)}, 0.0f, 72.0f / static_cast<float>(glow_->width),
                              rgba(palette::Ember, 0.34f));
                Vec2 g = Vec2{prop.x + 12.0f * f, prop.y} - origin;
                DrawTexturePro(*glow_, {0.0f, 0.0f, static_cast<float>(glow_->width), static_cast<float>(glow_->height)},
                               {roundPx(g.x - 56.0f), roundPx(g.y - 12.0f), 112.0f, 24.0f}, {0.0f, 0.0f}, 0.0f, rgba(palette::Lamp, 0.26f));
            }
        }
    }
    EndBlendMode();

    if (backdrop_) backdrop_->drawFront(bgCam, kViewW, kViewH, shader_);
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

namespace {

// Landmark kinds drawn from pack art. Everything else in `props` is drawn
// in code by drawProps.
struct LandmarkArt {
    const char* kind;
    const char* file;
};
constexpr std::array<LandmarkArt, 11> kLandmarks{{
    {"bush", "assets/tiles/gothicvania-cemetery/PNG/Environment/sliced-objects/bush-small.png"},
    {"grave_cross", "assets/tiles/gothicvania-cemetery/PNG/Environment/sliced-objects/bush-large.png"},
    {"statue", "assets/tiles/gothicvania-cemetery/PNG/Environment/sliced-objects/statue.png"},
    {"grave_1", "assets/tiles/gothicvania-cemetery/PNG/Environment/sliced-objects/stone-1.png"},
    {"grave_2", "assets/tiles/gothicvania-cemetery/PNG/Environment/sliced-objects/stone-2.png"},
    {"grave_3", "assets/tiles/gothicvania-cemetery/PNG/Environment/sliced-objects/stone-3.png"},
    {"grave_4", "assets/tiles/gothicvania-cemetery/PNG/Environment/sliced-objects/stone-4.png"},
    {"dead_tree", "assets/tiles/gothicvania-cemetery/PNG/Environment/sliced-objects/tree-1.png"},
    {"mossy_tree", "assets/tiles/gothicvania-cemetery/PNG/Environment/sliced-objects/tree-2.png"},
    {"fallen_tree", "assets/tiles/gothicvania-cemetery/PNG/Environment/sliced-objects/tree-3.png"},
    {"column", "assets/tiles/gothicvania-church/ENVIRONMENT/column.png"},
}};

}  // namespace

void WorldSim::drawLandmarks(Vec2 origin) {
    if (assetsForProps_ == nullptr) return;
    const AreaRow* area = services_.content.area(room_->row().areaId);
    palette::Rgba fog = backdrop_ ? palette::Rgba{backdrop_->row().fogColor.r, backdrop_->row().fogColor.g,
                                                  backdrop_->row().fogColor.b, 255}
                                  : palette::Mist;
    for (const PropRow& prop : room_->data().props) {
        float x = roundPx(prop.x - origin.x), y = roundPx(prop.y - origin.y);
        if (x < -220.0f || x > static_cast<float>(kViewW) + 220.0f) continue;
        if (prop.kind == "cage" && area != nullptr) {
            // A gibbet cage on a chain from the canopy: the dalang's
            // collection of puppets that failed him. Drawn in code.
            auto lvl = [&](int i) {
                const Color8& c = area->palette[static_cast<std::size_t>(i)];
                return Color{c.r, c.g, c.b, 255};
            };
            int cx = static_cast<int>(x), cy = static_cast<int>(y);
            float sway = services_.settings.reducedMotion ? 0.0f : std::sin(static_cast<float>(tick_) * 0.012f + prop.x) * 2.0f;
            int sx = cx + static_cast<int>(std::round(sway));
            for (int k = 0; k < cy + 10; k += 3) DrawRectangle(cx + static_cast<int>(std::round(sway * static_cast<float>(k) / static_cast<float>(cy + 10))), k, 1, 2, lvl(1));
            DrawRectangle(sx - 9, cy, 19, 2, lvl(2));
            DrawRectangle(sx - 9, cy + 28, 19, 2, lvl(2));
            for (int b = -9; b <= 9; b += 4) DrawRectangle(sx + b, cy + 1, 1, 28, lvl(1));
            DrawRectangle(sx - 7, cy - 4, 15, 4, lvl(1));
            DrawRectangle(sx - 3, cy - 6, 7, 2, lvl(2));
            // A slumped figure inside, only its outline catching the light.
            DrawRectangle(sx - 3, cy + 15, 6, 12, lvl(0));
            DrawRectangle(sx - 2, cy + 11, 4, 4, lvl(0));
            DrawRectangle(sx - 3, cy + 15, 1, 12, lvl(2));
            continue;
        }
        const LandmarkArt* art = nullptr;
        for (const LandmarkArt& a : kLandmarks)
            if (prop.kind == a.kind) art = &a;
        if (art == nullptr) continue;
        const Texture2D* tex = assetsForProps_->texture(art->file);
        if (tex == nullptr || tex->width == 0) continue;
        auto w = static_cast<float>(tex->width), h = static_cast<float>(tex->height);
        Rectangle src{0.0f, 0.0f, prop.flip ? -w : w, h};
        // Cooled first: the packs' brown bark would otherwise pass the
        // shader's red-accent test and glow orange.
        constexpr Color kCool{176, 186, 214, 255};
        // Through the area palette and part way into the fog, so a landmark
        // sits between the painted trees and the play layer.
        shader_.apply({.palette = true, .mix = 0.4f, .mixColor = fog, .paletteGain = 1.3f, .maxLevel = 3.0f});
        if (prop.kind == "fallen_tree") {
            // The giant lies on its side, half sunk, roots toward `flip`.
            float rot = prop.flip ? 84.0f : -84.0f;
            DrawTexturePro(*tex, src, {x, y + 10.0f, w, h}, {w * 0.5f, h * 0.72f}, rot, kCool);
        } else {
            DrawTextureRec(*tex, src, {std::round(x - w * 0.5f), std::round(y - h)}, kCool);
        }
        shader_.reset();
    }
}

void WorldSim::drawProps(Vec2 origin) const {
    // Camp dressing drawn in code from the area's own levels: tents, a
    // lantern post, a log bench and a signpost.
    const AreaRow* area = services_.content.area(room_->row().areaId);
    if (area == nullptr) return;
    auto lvl = [&](int i, float a = 1.0f) {
        const Color8& c = area->palette[static_cast<std::size_t>(i)];
        return Color{c.r, c.g, c.b, static_cast<unsigned char>(255.0f * a)};
    };
    for (const PropRow& prop : room_->data().props) {
        int x = static_cast<int>(roundPx(prop.x - origin.x));
        int y = static_cast<int>(roundPx(prop.y - origin.y));
        if (x < -80 || x > kViewW + 80) continue;
        float f = prop.flip ? -1.0f : 1.0f;
        auto fx = [&](float dx) { return static_cast<float>(x) + dx * f; };
        auto tri = [&](Vector2 a, Vector2 b, Vector2 c, Color col) {
            // raylib wants counter-clockwise order; mirroring flips it.
            if (prop.flip) DrawTriangle(a, c, b, col);
            else DrawTriangle(a, b, c, col);
        };
        auto fy = static_cast<float>(y);
        if (prop.kind == "tent") {
            DrawLineV({fx(-34.0f), fy}, {fx(0.0f), fy - 33.0f}, lvl(3));
            DrawLineV({fx(34.0f), fy}, {fx(0.0f), fy - 33.0f}, lvl(3));
            tri({fx(0.0f), fy - 31.0f}, {fx(-25.0f), fy}, {fx(0.0f), fy}, lvl(4));
            tri({fx(0.0f), fy - 31.0f}, {fx(0.0f), fy}, {fx(25.0f), fy}, lvl(3));
            tri({fx(4.0f), fy - 17.0f}, {fx(-1.0f), fy}, {fx(11.0f), fy}, lvl(0));
            DrawLineV({fx(0.0f), fy - 31.0f}, {fx(-25.0f), fy}, lvl(5, 0.7f));
            DrawLineV({fx(0.0f), fy - 35.0f}, {fx(0.0f), fy - 30.0f}, lvl(5));
            for (int i = -22; i < 24; i += 4) DrawPixel(static_cast<int>(fx(static_cast<float>(i))), y - 2, lvl(5, 0.6f));
            DrawRectangle(x - 27, y, 54, 1, lvl(0, 0.7f));
        } else if (prop.kind == "lantern") {
            DrawRectangle(x - 1, y - 44, 2, 44, lvl(3));
            DrawRectangle(x - 1, y - 44, static_cast<int>(10 * f), 2, lvl(3));
            int lx = static_cast<int>(fx(8.0f));
            DrawLine(lx, y - 42, lx, y - 38, lvl(0));
            DrawRectangle(lx - 3, y - 38, 7, 8, lvl(0));
            DrawRectangle(lx - 2, y - 37, 5, 6, lvl(7, 0.9f));
            DrawRectangle(lx - 3, y - 39, 7, 1, lvl(4));
        } else if (prop.kind == "bench") {
            DrawRectangle(x - 18, y - 4, 4, 4, lvl(3));
            DrawRectangle(x + 14, y - 4, 4, 4, lvl(3));
            DrawRectangle(x - 22, y - 9, 44, 5, lvl(4));
            DrawRectangle(x - 22, y - 9, 44, 1, lvl(5));
            DrawRectangle(x - 22, y - 9, 2, 5, lvl(5, 0.6f));
        } else if (prop.kind == "big_tent") {
            // The quartermaster's pavilion: two poles, a ridge, a scalloped
            // awning, the front flap tied back on a dark inside with a bedroll.
            constexpr float kHalf = 56.0f, kTop = 66.0f, kEave = 30.0f;
            tri({fx(-kHalf + 10.0f), fy - kEave}, {fx(kHalf - 10.0f), fy - kEave}, {fx(0.0f), fy - kTop}, lvl(4));
            tri({fx(0.0f), fy - kTop}, {fx(kHalf - 10.0f), fy - kEave}, {fx(kHalf + 6.0f), fy - kEave + 4.0f}, lvl(3));
            tri({fx(0.0f), fy - kTop}, {fx(-kHalf - 6.0f), fy - kEave + 4.0f}, {fx(-kHalf + 10.0f), fy - kEave}, lvl(3));
            DrawRectangle(static_cast<int>(std::min(fx(-kHalf + 4.0f), fx(kHalf - 4.0f))), y - static_cast<int>(kEave), static_cast<int>(2.0f * kHalf - 8.0f),
                          static_cast<int>(kEave), lvl(3));
            DrawRectangle(static_cast<int>(std::min(fx(-26.0f), fx(26.0f))), y - 26, 52, 26, lvl(1));
            DrawRectangle(static_cast<int>(std::min(fx(-26.0f), fx(26.0f))), y - 26, 52, 3, lvl(0));
            // A lamp burning low inside, hung from the ridge pole.
            DrawLine(static_cast<int>(fx(-4.0f)), y - 26, static_cast<int>(fx(-4.0f)), y - 18, lvl(0));
            DrawRectangle(static_cast<int>(fx(-4.0f)) - 2, y - 18, 5, 5, rgba(palette::Lamp, 0.85f));
            tri({fx(-26.0f), fy - 27.0f}, {fx(-26.0f), fy}, {fx(-12.0f), fy}, lvl(4));
            tri({fx(26.0f), fy - 27.0f}, {fx(12.0f), fy}, {fx(26.0f), fy}, lvl(4));
            DrawRectangle(static_cast<int>(std::min(fx(-10.0f), fx(14.0f))), y - 5, 24, 5, lvl(2));
            DrawRectangle(static_cast<int>(std::min(fx(-10.0f), fx(14.0f))), y - 5, 24, 1, lvl(5, 0.6f));
            for (int i = -48; i <= 48; i += 8) {
                int sx = static_cast<int>(fx(static_cast<float>(i)));
                DrawRectangle(sx - 3, y - static_cast<int>(kEave), 7, 2, lvl(5, 0.8f));
                DrawRectangle(sx - 2, y - static_cast<int>(kEave) + 2, 5, 1, lvl(5, 0.5f));
            }
            DrawLineV({fx(0.0f), fy - kTop - 6.0f}, {fx(0.0f), fy - kTop + 2.0f}, lvl(5));
            DrawLineV({fx(-kHalf - 6.0f), fy - kEave + 4.0f}, {fx(-kHalf - 18.0f), fy}, lvl(2));
            DrawLineV({fx(kHalf + 6.0f), fy - kEave + 4.0f}, {fx(kHalf + 18.0f), fy}, lvl(2));
            DrawLineV({fx(0.0f), fy - kTop}, {fx(-kHalf + 10.0f), fy - kEave}, lvl(5, 0.7f));
            // A pennant on the ridge pole, in the camp's ember.
            tri({fx(0.0f), fy - kTop - 6.0f}, {fx(0.0f), fy - kTop - 1.0f}, {fx(9.0f), fy - kTop - 3.0f}, rgba(palette::Ember, 0.9f));
            DrawRectangle(x - static_cast<int>(kHalf) - 4, y, static_cast<int>(2.0f * kHalf) + 8, 1, lvl(0, 0.7f));
        } else if (prop.kind == "cart") {
            // A handcart left by the fire: plank bed, sacks and a barrel,
            // two spoked wheels, the shafts resting on the ground.
            auto wheel = [&](float cx) {
                int wx = static_cast<int>(fx(cx)), wy = y - 11;
                DrawCircle(wx, wy, 11.0f, lvl(0));
                DrawCircle(wx, wy, 9.0f, lvl(3));
                DrawCircle(wx, wy, 7.0f, lvl(1));
                for (int k = 0; k < 6; ++k) {
                    float a = static_cast<float>(k) * 0.5236f;
                    DrawLineV({static_cast<float>(wx), static_cast<float>(wy)},
                              {static_cast<float>(wx) + std::cos(a) * 8.0f, static_cast<float>(wy) + std::sin(a) * 8.0f}, lvl(3));
                }
                DrawCircle(wx, wy, 2.0f, lvl(5));
            };
            int bedL = static_cast<int>(std::min(fx(-30.0f), fx(26.0f)));
            DrawRectangle(bedL, y - 24, 56, 8, lvl(0));
            DrawRectangle(bedL + 1, y - 23, 54, 6, lvl(4));
            DrawRectangle(bedL + 1, y - 23, 54, 1, lvl(6, 0.6f));
            for (int k = 1; k < 4; ++k) DrawRectangle(bedL + k * 14, y - 23, 1, 6, lvl(2));
            DrawLineV({fx(26.0f), fy - 20.0f}, {fx(52.0f), fy - 1.0f}, lvl(3));
            DrawLineV({fx(26.0f), fy - 18.0f}, {fx(50.0f), fy}, lvl(2));
            // Load: two sacks and a small barrel.
            DrawEllipse(static_cast<int>(fx(-18.0f)), y - 30, 9.0f, 7.0f, lvl(0));
            DrawEllipse(static_cast<int>(fx(-18.0f)), y - 30, 8.0f, 6.0f, lvl(5));
            DrawEllipse(static_cast<int>(fx(-4.0f)), y - 29, 7.0f, 6.0f, lvl(0));
            DrawEllipse(static_cast<int>(fx(-4.0f)), y - 29, 6.0f, 5.0f, lvl(4));
            DrawRectangle(static_cast<int>(fx(12.0f)) - 6, y - 40, 12, 16, lvl(0));
            DrawRectangle(static_cast<int>(fx(12.0f)) - 5, y - 39, 10, 14, lvl(3));
            DrawRectangle(static_cast<int>(fx(12.0f)) - 5, y - 35, 10, 1, lvl(1));
            DrawRectangle(static_cast<int>(fx(12.0f)) - 5, y - 29, 10, 1, lvl(1));
            wheel(-16.0f);
            wheel(14.0f);
        } else if (prop.kind == "lamp_post") {
            // A tall post with a hooded lantern; its light pool is drawn
            // with the other glows.
            DrawRectangle(x - 2, y - 74, 3, 74, lvl(2));
            DrawRectangle(x - 1, y - 74, 1, 74, lvl(4, 0.7f));
            DrawRectangle(x - 4, y - 4, 9, 4, lvl(1));
            DrawRectangle(x - 2, y - 74, static_cast<int>(14 * f), 2, lvl(2));
            DrawLineV({fx(0.0f), fy - 62.0f}, {fx(8.0f), fy - 73.0f}, lvl(2));
            int lx = static_cast<int>(fx(12.0f));
            DrawLine(lx, y - 72, lx, y - 66, lvl(0));
            tri({static_cast<float>(lx), fy - 69.0f}, {static_cast<float>(lx) - 6.0f * f, fy - 64.0f}, {static_cast<float>(lx) + 6.0f * f, fy - 64.0f}, lvl(1));
            DrawRectangle(lx - 4, y - 64, 9, 10, lvl(0));
            DrawRectangle(lx - 3, y - 63, 7, 8, rgba(palette::Lamp, 0.95f));
            DrawRectangle(lx - 1, y - 63, 1, 8, lvl(0));
            DrawRectangle(lx - 4, y - 54, 9, 2, lvl(1));
        } else if (prop.kind == "crates") {
            // Two supply crates, the small one set askew on the big one.
            auto crate = [&](int cx, int bottom, int w, int h) {
                DrawRectangle(cx - w / 2, bottom - h, w, h, lvl(0));
                DrawRectangle(cx - w / 2 + 1, bottom - h + 1, w - 2, h - 2, lvl(3));
                DrawRectangle(cx - w / 2 + 1, bottom - h + 1, w - 2, 1, lvl(5, 0.7f));
                for (int k = 1; k < 3; ++k) DrawRectangle(cx - w / 2 + 1, bottom - h + k * h / 3, w - 2, 1, lvl(2));
                DrawLine(cx - w / 2 + 1, bottom - 2, cx + w / 2 - 2, bottom - h + 1, lvl(2));
            };
            crate(static_cast<int>(fx(0.0f)), y, 18, 14);
            crate(static_cast<int>(fx(3.0f)), y - 14, 12, 10);
            crate(static_cast<int>(fx(-16.0f)), y, 10, 8);
        } else if (prop.kind == "log_seat") {
            // A split log to sit on by the fire: bark, a cut face with rings.
            DrawRectangle(x - 20, y - 9, 40, 9, lvl(0));
            DrawRectangle(x - 19, y - 8, 38, 7, lvl(3));
            DrawRectangle(x - 19, y - 8, 38, 1, lvl(5, 0.8f));
            for (int k = -14; k < 16; k += 7) DrawRectangle(x + k, y - 5, 4, 1, lvl(2));
            DrawRectangle(static_cast<int>(fx(18.0f)) - 3, y - 9, 6, 9, lvl(0));
            DrawRectangle(static_cast<int>(fx(18.0f)) - 2, y - 8, 4, 7, lvl(5));
            DrawPixel(static_cast<int>(fx(18.0f)), y - 5, lvl(3));
        } else if (prop.kind == "stone_ring") {
            // Hearth stones around the fire, lit on the side facing it.
            constexpr int kOffsets[] = {-21, -15, -9, 9, 15, 21};
            for (int dx : kOffsets) {
                int w = 6 - (dx < 0 ? -dx : dx) / 12;
                DrawRectangle(x + dx - w / 2, y - 4, w, 4, lvl(1));
                DrawRectangle(x + dx - w / 2 + 1, y - 5, w - 2, 1, lvl(1));
                DrawRectangle(x + dx + (dx < 0 ? w / 2 - 2 : -w / 2 + 1), y - 4, 1, 3, lvl(6, 0.8f));
            }
        } else if (prop.kind == "woodpile") {
            // Split logs stacked three, two, one; end grain toward us.
            auto end = [&](int cx, int cy) {
                DrawRectangle(cx - 3, cy - 3, 7, 7, lvl(0));
                DrawRectangle(cx - 2, cy - 2, 5, 5, lvl(4));
                DrawPixel(cx, cy, lvl(2));
                DrawRectangle(cx - 2, cy - 2, 5, 1, lvl(6, 0.6f));
            };
            for (int i = 0; i < 3; ++i) end(x - 7 + i * 7, y - 4);
            for (int i = 0; i < 2; ++i) end(x - 3 + i * 7, y - 11);
            end(x + 1, y - 18);
            DrawLineV({fx(12.0f), fy}, {fx(18.0f), fy - 16.0f}, lvl(3));  // an axe left leaning on it
            DrawRectangle(static_cast<int>(fx(17.0f)) - 2, y - 18, 5, 3, lvl(5));
        } else if (prop.kind == "banner") {
            // The camp's standard: a tall pole, an ember cloth with a torn
            // hem that stirs in the draught (still with reduced motion).
            DrawRectangle(x - 1, y - 70, 2, 70, lvl(2));
            DrawRectangle(x - 6, y - 70, 12, 2, lvl(3));
            float t = services_.settings.reducedMotion ? 0.0f : static_cast<float>(tick_) * 0.025f;
            for (int k = 0; k < 30; ++k) {
                int sway = static_cast<int>(std::round(std::sin(t + static_cast<float>(k) * 0.18f) * static_cast<float>(k) / 14.0f));
                int hem = k > 24 ? (k % 3) * 2 : 0;
                Color cloth = k < 2 ? rgba(palette::Crimson) : rgba(palette::Ember, 0.92f);
                DrawRectangle(x + 1 + sway, y - 68 + k, 12 - hem / 2, 1, cloth);
                if (k == 8) DrawRectangle(x + 5 + sway, y - 68 + k, 4, 4, rgba(palette::Lamp, 0.85f));
            }
        } else if (prop.kind == "rack") {
            // A weapon rack: two crossed posts, a spear and a sword resting.
            DrawLineV({fx(-8.0f), fy}, {fx(0.0f), fy - 26.0f}, lvl(3));
            DrawLineV({fx(8.0f), fy}, {fx(0.0f), fy - 26.0f}, lvl(3));
            DrawRectangle(x - 10, y - 14, 20, 2, lvl(3));
            DrawLineV({fx(-4.0f), fy}, {fx(6.0f), fy - 40.0f}, lvl(4));
            tri({fx(6.0f), fy - 46.0f}, {fx(4.0f), fy - 39.0f}, {fx(8.0f), fy - 40.0f}, lvl(6));
            DrawLineV({fx(4.0f), fy}, {fx(-3.0f), fy - 30.0f}, lvl(6, 0.8f));
            DrawRectangle(static_cast<int>(fx(2.0f)) - 3, y - 8, 7, 2, lvl(2));
        } else if (prop.kind == "signpost") {
            DrawRectangle(x - 1, y - 30, 3, 30, lvl(3));
            Color plank = lvl(4), edge = lvl(5, 0.8f);
            DrawRectangle(static_cast<int>(std::min(fx(1.0f), fx(19.0f))), y - 28, 18, 6, plank);
            tri({fx(19.0f), fy - 28.0f}, {fx(19.0f), fy - 22.0f}, {fx(23.0f), fy - 25.0f}, plank);
            DrawRectangle(static_cast<int>(std::min(fx(3.0f), fx(15.0f))), y - 26, 12, 1, edge);
            DrawRectangle(static_cast<int>(std::min(fx(-1.0f), fx(-15.0f))), y - 19, 14, 5, plank);
            tri({fx(-15.0f), fy - 19.0f}, {fx(-19.0f), fy - 16.5f}, {fx(-15.0f), fy - 14.0f}, plank);
        }
    }
}

void WorldSim::drawSeals(Vec2 origin) const {
    // A way this build does not open yet is strung shut with crimson thread,
    // the same thread the dalang's puppets hang from.
    float t = static_cast<float>(tick_);
    bool still = services_.settings.reducedMotion;
    for (const RoomLinkRow& l : room_->data().links) {
        if (!l.sealed) continue;
        Rect r = sealRect(l);
        int x0 = static_cast<int>(roundPx(r.x - origin.x)), y0 = static_cast<int>(roundPx(r.y - origin.y));
        int w = static_cast<int>(r.w), h = static_cast<int>(r.h);
        if (x0 > kViewW || x0 + w < 0) continue;
        if (l.edge == LinkEdge::Door) {
            // Stone gate: two pillars and a lintel, dark inside, threads across.
            Color stone{0x3C, 0x26, 0x22, 255}, stoneHi{0x5C, 0x3A, 0x2A, 255};
            DrawRectangle(x0 + 8, y0 + 14, w - 16, h - 14, rgba(palette::Ink));
            DrawRectangle(x0, y0 + 6, 10, h - 6, stone);
            DrawRectangle(x0 + w - 10, y0 + 6, 10, h - 6, stone);
            DrawRectangle(x0 - 4, y0, w + 8, 10, stone);
            DrawRectangle(x0 - 4, y0, w + 8, 1, stoneHi);
            DrawRectangle(x0 + 1, y0 + 10, 1, h - 10, stoneHi);
            DrawRectangle(x0 + w - 9, y0 + 10, 1, h - 10, stoneHi);
            for (int i = 0; i < 7; ++i) {
                float sway = still ? 0.0f : std::sin(t * 0.02f + static_cast<float>(i)) * 1.5f;
                float a = static_cast<float>(x0 + 12 + i * (w - 24) / 6);
                DrawLineV({a + sway, static_cast<float>(y0 + 12)}, {a, static_cast<float>(y0 + h)}, rgba(palette::Crimson, 0.85f));
            }
            for (int yy = y0 + 24; yy < y0 + h - 6; yy += 20)
                DrawLineV({static_cast<float>(x0 + 10), static_cast<float>(yy)}, {static_cast<float>(x0 + w - 10), static_cast<float>(yy + 6)},
                          rgba(palette::Crimson, 0.7f));
            // A ring sigil on the lintel: three bosses' threads to cut.
            DrawCircleLines(x0 + w / 2, y0 + 5, 3.5f, rgba(palette::CrimsonHi, 0.9f));
            continue;
        }
        // An old shaft in the floor: a ring of curb stones round a dark
        // mouth, netted shut with the thread.
        DrawRectangle(x0 + 2, y0, w - 4, std::min(h, 40), rgba(palette::Ink));
        DrawRectangleGradientV(x0 + 2, y0 + std::min(h, 40), w - 4, 20, rgba(palette::Ink), rgba(palette::Ink, 0.0f));
        {
            Color curb{0x3A, 0x36, 0x40, 255}, curbHi{0x5E, 0x5A, 0x66, 255}, curbLo{0x1C, 0x18, 0x22, 255};
            for (int side = 0; side < 2; ++side) {
                int cx = side == 0 ? x0 - 6 : x0 + w - 6;
                DrawRectangle(cx, y0 - 9, 12, 10, curbLo);
                DrawRectangle(cx + 1, y0 - 8, 10, 8, curb);
                DrawRectangle(cx + 1, y0 - 8, 10, 1, curbHi);
                DrawRectangle(cx + 5, y0 - 4, 1, 4, curbLo);
            }
            for (int bx = x0 + 6; bx < x0 + w - 6; bx += 9) {
                int bw = std::min(9, x0 + w - 6 - bx);
                DrawRectangle(bx, y0 - 4, bw, 5, curbLo);
                DrawRectangle(bx + 1, y0 - 3, bw - 2, 3, curb);
                DrawRectangle(bx + 1, y0 - 3, bw - 2, 1, curbHi);
            }
        }
        for (int i = 0; i <= w; i += 8) {
            float sag = still ? 2.0f : 2.0f + std::sin(t * 0.03f + static_cast<float>(i)) * 0.8f;
            DrawLineV({static_cast<float>(x0 + i), static_cast<float>(y0)}, {static_cast<float>(x0 + i + 10), static_cast<float>(y0) + sag + 3.0f},
                      rgba(palette::Crimson, 0.9f));
            DrawLineV({static_cast<float>(x0 + i + 10), static_cast<float>(y0)}, {static_cast<float>(x0 + i), static_cast<float>(y0) + sag + 3.0f},
                      rgba(palette::Crimson, 0.75f));
        }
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
