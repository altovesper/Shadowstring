#pragma once

#include <string>

#include "entities/Entity.hpp"

namespace ss {

// Perapian: the rest point the hero rises at. Drawn in code (logs, flame
// particles and a flickering light) so the only warm thing in the forest
// is the fire, as the art direction asks.
class Campfire final : public Entity {
public:
    Campfire(Vec2 feet, std::string spawnId) : Entity(Kind::Campfire), spawnId_(std::move(spawnId)) { teleport(feet); }
    const std::string& spawnId() const { return spawnId_; }
    // Brighter and taller while the hero rests by it.
    void setStoked(bool on) { stoked_ = on; }
    bool stoked() const { return stoked_; }

    void settle(TickContext& ctx) override;
    void draw(RenderContext& rc) const override;
    // The ring of stones and crossed logs, feet at (x, y) in view pixels.
    // Shared with the slot screen so both fires are the same fire.
    static void drawLogs(int x, int y);
    Rect bounds() const override { return {position_.x - 10.0f, position_.y - 12.0f, 20.0f, 12.0f}; }
    float flicker() const { return flicker_; }

private:
    float flicker_ = 1.0f;
    float phase_ = 0.0f;
    std::string spawnId_;
    bool stoked_ = false;
};

}  // namespace ss
