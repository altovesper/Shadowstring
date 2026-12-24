#pragma once

#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "combat/CombatSystem.hpp"
#include "combat/HitStop.hpp"
#include "core/EventBus.hpp"
#include "core/Input.hpp"
#include "core/Palette.hpp"
#include "core/Random.hpp"
#include "factories/AttackLibrary.hpp"
#include "factories/EntityFactory.hpp"
#include "factories/RoomFactory.hpp"
#include "fx/Particles.hpp"
#include "render/SpriteShader.hpp"
#include "world/Backdrop.hpp"
#include "world/CameraRig.hpp"
#include "world/Room.hpp"

struct Texture;
typedef struct Texture Texture2D;

namespace ss {

class AssetCache;
class Boss;
class ContentDb;
class Player;
class PlayerController;
class SpriteLibrary;
struct Settings;
struct Viewport;

// The running world: one room, the hero, combat, camera and effects. Both
// the story mode and (later) the boss rush own one of these.
class WorldSim {
public:
    struct Services {
        const ContentDb& content;
        Settings& settings;
        AssetCache* assets = nullptr;          // null in tests: no drawing
        const SpriteLibrary* sprites = nullptr;
    };

    WorldSim(Services services, const std::string& roomId);
    ~WorldSim();
    WorldSim(const WorldSim&) = delete;
    WorldSim& operator=(const WorldSim&) = delete;

    void tick(const InputFrame& input);
    void render(float alpha);
    void drawDebug(const Viewport& vp, float alpha) const;

    Player& player() { return *player_; }
    const Player& player() const { return *player_; }
    Room& room() { return *room_; }
    const Room& room() const { return *room_; }
    EventBus& bus() { return bus_; }
    const CameraRig& camera() const { return camera_; }
    const HitStop& hitStop() const { return hitStop_; }
    const ParticleSystem& particles() const { return particles_; }
    std::uint64_t ticks() const { return tick_; }
    float hurtPulse() const { return hurtPulse_; }
    float fade() const { return fade_; }
    std::size_t enemiesAlive() const;
    bool enemyNear(float radius) const;

    // Boss fight, read by the HUD and the intro and reward cards.
    const std::string& roomId() const { return roomId_; }
    const Boss* boss() const { return boss_; }
    Boss* boss() { return boss_; }
    bool bossDefeated(const std::string& bossId) const { return defeatedBosses_.contains(bossId); }
    bool inputLocked() const;
    int rewardCardTicks() const { return rewardCard_; }
    float screenFlash() const { return flash_ > 0 ? 0.3f : 0.0f; }
    bool slowMotion() const { return slowMoTicks_ > 0; }
    bool gateClosed() const { return gateClosed_; }
    int deaths() const { return deaths_; }
    // Where a Bayang waits, if one does.
    struct ShadeMark {
        std::string roomId;
        Vec2 at{};
        int shards = 0;
    };
    const std::optional<ShadeMark>& shade() const { return shade_; }
    // Developer shortcut (--dev, F6): end the boss's current phase.
    void devEndPhase();
    SpriteShader& shader() { return shader_; }
    AssetCache* assets() const { return services_.assets; }

private:
    struct Transition {
        int ticks = -1;
        std::string toRoom;
        std::string toLink;
    };

    void respawn();
    void enterRoom(const std::string& roomId, Vec2 feet, Facing facing);
    void enterRoomByLink(const std::string& roomId, const std::string& linkId);
    void bindRoom();
    void checkLinks();
    void tickArena(const InputFrame& input);
    void tickPickups();
    void setGate(bool closed);
    void drawGate(Vec2 origin) const;
    void spawnAmbientMotes();
    Vec2 campfirePoint() const;
    TickContext makeContext();

    Services services_;
    std::string roomId_;
    AttackLibrary attacks_;
    EntityFactory entityFactory_;
    RoomFactory roomFactory_;
    std::unique_ptr<Room> room_;
    std::unique_ptr<Player> player_;
    PlayerController* playerController_ = nullptr;  // owned by the hero
    std::unique_ptr<Backdrop> backdrop_;
    EventBus bus_;
    CombatSystem combat_;
    HitStop hitStop_;
    CameraRig camera_;
    ParticleSystem particles_;
    Rng rng_{0x5EED5EEDull};
    SpriteShader shader_;
    const Texture2D* tileSheet_ = nullptr;
    const Texture2D* glow_ = nullptr;
    const Texture2D* shafts_ = nullptr;
    std::vector<Subscription> subscriptions_;
    std::uint64_t tick_ = 0;
    float hurtPulse_ = 0.0f;
    float fade_ = 1.0f;     // starts black, fades in
    int respawnTicks_ = -1;
    Vec2 lastOrigin_{};

    Boss* boss_ = nullptr;                 // owned by the room
    Transition transition_;
    std::string respawnRoom_;
    Vec2 respawnAt_{};
    Vec2 lastGround_{};
    std::optional<ShadeMark> shade_;
    std::set<std::string> defeatedBosses_;
    std::set<std::string> metBosses_;
    bool gateClosed_ = false;
    bool rewardSpawned_ = false;
    int rewardCard_ = -1;                  // ticks the ability card has shown, -1 when hidden
    int slowMoTicks_ = 0;
    float slowAcc_ = 0.0f;
    int flash_ = 0;
    int deaths_ = 0;
    palette::Rgba keyColor_{};
    float keyScale_ = 1.0f;
    const BackdropRow* backdropRow_ = nullptr;
};

}  // namespace ss
