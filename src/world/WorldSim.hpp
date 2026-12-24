#pragma once

#include <memory>
#include <string>
#include <vector>

#include "combat/CombatSystem.hpp"
#include "combat/HitStop.hpp"
#include "core/EventBus.hpp"
#include "core/Input.hpp"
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

private:
    void respawn();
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
};

}  // namespace ss
