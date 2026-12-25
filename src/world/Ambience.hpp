#pragma once

#include <cstdint>
#include <vector>

#include "core/Math.hpp"
#include "data/Rows.hpp"

namespace ss {

// The life of a room that is not part of the fight (added 25 Dec 2026):
// fireflies, falling leaves, crows that take off when the hero comes near,
// and the dalang's crimson threads hanging from the canopy with the
// pieces of failed puppets still tied on, swinging when brushed.
//
// It keeps its own random stream, so it never shifts the simulation's
// rolls: a replayed input script plays the same fight with or without it.
// What a room gets comes from data: firefly and leaf counts on the area
// row, crows and threads as props in the room file.
class Ambience {
public:
    void reset(const RoomData& room, const AreaRow* area, std::uint32_t seed);
    // `hero` is the hero's feet, `heroVx` their run speed (threads swing with it).
    void tick(float dt, Vec2 hero, float heroVx, bool reducedMotion);

    // Behind the play layer: threads and perched crows.
    void drawBack(Vec2 origin, int viewW, int viewH) const;
    // In front of everything in the world: leaves and flying crows.
    void drawFront(Vec2 origin, int viewW, int viewH) const;
    // Additive pass: the fireflies' glow.
    void drawGlow(Vec2 origin, int viewW, int viewH) const;

    std::size_t threads() const { return threads_.size(); }
    std::size_t crowsPerched() const;

private:
    struct Firefly {
        Vec2 pos;
        Vec2 vel;
        float phase = 0.0f;
    };
    struct Leaf {
        Vec2 pos;
        float phase = 0.0f;
        float fall = 0.0f;
    };
    struct Crow {
        Vec2 pos;
        Vec2 vel;
        float dir = 1.0f;
        float bob = 0.0f;
        bool flying = false;
        bool gone = false;
    };
    // A thread from the canopy, swinging as a pendulum from its top.
    struct Thread {
        float x = 0.0f;
        float length = 0.0f;
        float angle = 0.0f;
        float spin = 0.0f;  // angular velocity
        int charm = 0;      // what hangs at the end: 0 an arm, 1 a mask, 2 a bell
    };

    float rand01();
    Vec2 threadEnd(const Thread& t) const;

    std::vector<Firefly> flies_;
    std::vector<Leaf> leaves_;
    std::vector<Crow> crows_;
    std::vector<Thread> threads_;
    Rect bounds_{};
    float time_ = 0.0f;
    std::uint32_t state_ = 1;
    Color8 leafA_{0x52, 0x5C, 0x70, 0xFF};
    Color8 leafB_{0x8C, 0x93, 0xA6, 0xFF};
    Color8 ink_{0x0A, 0x0E, 0x14, 0xFF};
    Color8 fly_{0xFF, 0xD9, 0xA0, 0xFF};
};

}  // namespace ss
