#pragma once

// A player made only of keyboard presses. It plans each room with the same
// jump-arc search the content validator uses (world/Traversal.hpp), then
// plays the plan through InputFrames: walk to the take-off spot, press
// jump, push left or right, steer onto the landing once above it, swing at
// monsters in the way, heal when low. Nothing is teleported. Its frames
// are written as `--script` files (tests/routes/) and replayed by the tests.

#include <cmath>
#include <cstdio>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "TestWorld.hpp"
#include "core/Tuning.hpp"
#include "entities/Campfire.hpp"
#include "entities/Enemy.hpp"
#include "entities/Pickup.hpp"
#include "world/Tilemap.hpp"
#include "world/Traversal.hpp"

namespace ss::test {

struct RouteGoal {
    enum class Kind { ExitLeft, ExitRight, Pickup, Point, Rest };
    Kind kind = Kind::ExitRight;
    std::string spawnId;  // Pickup
    float x = 0.0f;       // Point
};

struct RouteLeg {
    std::string room;
    std::vector<RouteGoal> goals;
};

inline RouteGoal exitLeft() { return {RouteGoal::Kind::ExitLeft, {}, 0.0f}; }
inline RouteGoal exitRight() { return {RouteGoal::Kind::ExitRight, {}, 0.0f}; }
inline RouteGoal pickup(std::string id) { return {RouteGoal::Kind::Pickup, std::move(id), 0.0f}; }
inline RouteGoal point(float x) { return {RouteGoal::Kind::Point, {}, x}; }
inline RouteGoal rest() { return {RouteGoal::Kind::Rest, {}, 0.0f}; }

class RouteBot {
public:
    RouteBot(World& world, bool dash) : w_(world), dash_(dash) {}

    // Plays the legs in order. True when the hero finished every goal of
    // every leg (the last leg's last goal included) within the budget.
    bool play(const std::vector<RouteLeg>& legs, int budgetTicks) {
        legs_ = legs;
        leg_ = 0;
        goal_ = 0;
        for (int t = 0; t < budgetTicks; ++t) {
            if (w_.hero().dead() || w_.sim->deaths() > deaths0_) return fail("the hero died in " + w_.sim->roomId());
            if (leg_ >= legs_.size()) return true;
            const std::string& room = w_.sim->roomId();
            if (room != legs_[leg_].room) {
                // Walked through a door: it must be the next leg's room.
                const auto& goals = legs_[leg_].goals;
                bool exiting = goal_ >= goals.size() ||
                               (goal_ + 1 == goals.size() && (goals[goal_].kind == RouteGoal::Kind::ExitLeft ||
                                                               goals[goal_].kind == RouteGoal::Kind::ExitRight));
                if (leg_ + 1 < legs_.size() && room == legs_[leg_ + 1].room && exiting) {
                    log.push_back(legs_[leg_].room + " done at tick " + std::to_string(t) + ", hp " +
                                  std::to_string(hero().health.current));
                    ++leg_;
                    goal_ = 0;
                    map_.reset();
                    phase_ = Phase::Ground;
                    plan_.clear();
                } else if (!w_.sim->inputLocked()) {
                    return fail("entered " + room + " while playing " + legs_[leg_].room);
                }
            }
            if (hero().health.current < lastHp_) note("hurt, hp " + std::to_string(hero().health.current));
            lastHp_ = hero().health.current;
            tick_ = t;
            InputFrame in = decide();
            frames_.push_back(in);
            w_.sim->tick(in);
            prevJumpHeld_ = in.jumpHeld;
            if (leg_ < legs_.size() && goal_ >= legs_[leg_].goals.size() && leg_ + 1 == legs_.size()) {
                log.push_back(legs_[leg_].room + " done at tick " + std::to_string(t));
                return true;
            }
        }
        return fail("ran out of time in " + w_.sim->roomId() + " (leg " + std::to_string(leg_) + ", goal " + std::to_string(goal_) + ")");
    }

    const std::vector<InputFrame>& frames() const { return frames_; }
    std::vector<std::string> log;
    std::vector<std::string> trace;
    std::string failure;

private:
    void note(const std::string& what) {
        char buf[96];
        std::snprintf(buf, sizeof buf, "t%d (%.0f,%.0f) ", tick_, static_cast<double>(hero().position().x),
                      static_cast<double>(hero().position().y));
        trace.push_back(buf + what);
        if (trace.size() > 14) trace.erase(trace.begin());
    }

    bool fail(std::string why) {
        failure = std::move(why);
        for (const std::string& l : trace) failure += "\n  " + l;
        return false;
    }

    Player& hero() { return w_.hero(); }

    void ensureMap() {
        if (map_ && mapRoom_ == w_.sim->roomId()) return;
        map_ = std::make_unique<TraversalMap>(w_.sim->room().tiles(), JumpModel::comfortable(), dash_);
        mapRoom_ = w_.sim->roomId();
        plan_.clear();
    }

    int here() const {
        if (!w_.hero().body.grounded) return -1;
        return map_->nodeAt(w_.hero().position());
    }

    // Target node for the current goal, or a side for exits (-1 left, -2 right).
    int goalTarget(const RouteGoal& g) {
        switch (g.kind) {
            case RouteGoal::Kind::ExitLeft: return -1;
            case RouteGoal::Kind::ExitRight: return -2;
            case RouteGoal::Kind::Pickup:
                for (const auto& e : w_.sim->room().entities())
                    if (e->kind() == Entity::Kind::Pickup && static_cast<Pickup&>(*e).spawnId() == g.spawnId)
                        return nearestNode(e->position());
                return -3;
            case RouteGoal::Kind::Point: return nearestNode({g.x, floorBelow(g.x)});
            case RouteGoal::Kind::Rest:
                for (const auto& e : w_.sim->room().entities())
                    if (e->kind() == Entity::Kind::Campfire) return nearestNode(e->position() + Vec2{10.0f, 0.0f});
                return -3;
        }
        return -3;
    }

    float floorBelow(float x) const {
        const Tilemap& t = w_.sim->room().tiles();
        int col = static_cast<int>(x / 16.0f);
        for (int row = 0; row < t.height(); ++row)
            if (t.solid(col, row)) return static_cast<float>(row * 16);
        return 0.0f;
    }

    int nearestNode(Vec2 feet) const {
        int best = -1;
        float bestD = 1e9f;
        for (std::size_t i = 0; i < map_->nodes().size(); ++i) {
            Vec2 f = map_->nodes()[i].feet();
            float d = std::fabs(f.x - feet.x) + 2.0f * std::fabs(f.y - feet.y);
            if (d < bestD) {
                bestD = d;
                best = static_cast<int>(i);
            }
        }
        return best;
    }

    bool goalDone(const RouteGoal& g) {
        switch (g.kind) {
            case RouteGoal::Kind::Pickup: return w_.sim->progress().has(FlagKind::PickupTaken, g.spawnId);
            case RouteGoal::Kind::Point: return hero().body.grounded && std::fabs(hero().position().x - g.x) < 12.0f;
            case RouteGoal::Kind::Rest: return rested_;
            default: return false;  // exits finish by changing room
        }
    }

    const Enemy* threat() {
        const Enemy* best = nullptr;
        float bestD = 1e9f;
        Vec2 p = hero().position();
        for (const auto& e : w_.sim->room().entities()) {
            if (e->kind() != Entity::Kind::Enemy || !e->alive()) continue;
            const auto& en = static_cast<const Enemy&>(*e);
            if (en.dying()) continue;
            Vec2 d = en.position() - p;
            float reach = en.flyer() ? 50.0f : 46.0f;
            if (std::fabs(d.x) > reach || d.y < -64.0f || d.y > 24.0f) continue;
            if (std::fabs(d.x) < bestD) {
                bestD = std::fabs(d.x);
                best = &en;
            }
        }
        return best;
    }

    const Enemy* nearFlyer() {
        Vec2 p = hero().position();
        for (const auto& e : w_.sim->room().entities()) {
            if (e->kind() != Entity::Kind::Enemy || !e->alive()) continue;
            const auto& en = static_cast<const Enemy&>(*e);
            if (!en.flyer() || en.dying()) continue;
            Vec2 d = en.position() - p;
            if (std::fabs(d.x) < 130.0f && d.y > -140.0f && d.y < 60.0f) return &en;
        }
        return nullptr;
    }

    void press(InputFrame& in) {
        // A key can only be pressed again after it was let go.
        if (prevJumpHeld_) return;
        in.jumpPressed = true;
        in.jumpHeld = true;
    }

    InputFrame decide() {
        InputFrame in;
        if (leg_ >= legs_.size()) return in;
        if (w_.sim->resting()) {
            // Kneel for a moment, then any jump gets the hero up.
            if (++restTicks_ > 150) {
                press(in);
                rested_ = true;
            }
            return in;
        }
        if (w_.sim->inputLocked()) return in;
        ensureMap();
        const auto& goals = legs_[leg_].goals;
        while (goal_ < goals.size() && goalDone(goals[goal_])) {
            ++goal_;
            plan_.clear();
            rested_ = false;
            restTicks_ = 0;
        }
        if (goal_ >= goals.size()) return in;
        const RouteGoal& g = goals[goal_];

        bool grounded = hero().body.grounded;
        if (phase_ == Phase::Fly) return fly();

        // On the ground: deal with monsters first, then heal, then move.
        if (grounded) {
            if (const Enemy* e = threat()) {
                float dx = e->position().x - hero().position().x;
                Facing want = dx >= 0.0f ? Facing::Right : Facing::Left;
                if (hero().facing != want) {
                    in.moveX = sign(want);
                } else if (attackCooldown_ <= 0) {
                    in.attackPressed = true;
                    attackCooldown_ = 18;
                }
                --attackCooldown_;
                plan_.clear();
                return in;
            }
            --attackCooldown_;
            if (hero().health.current <= 2 && hero().ember() >= 3 && !w_.sim->enemyNear(140.0f)) {
                in.healHeld = true;
                return in;
            }
        }
        if (!grounded) return in;  // knocked into the air: wait to land
        // A flying eye close by: hold the ground and meet it with the sword
        // rather than be knocked out of a jump over thorns. If it hangs back
        // too long, go anyway.
        if (const Enemy* f = nearFlyer(); f != nullptr && waitedForFlyer_ < 300) {
            ++waitedForFlyer_;
            float dx = f->position().x - hero().position().x;
            Facing want = dx >= 0.0f ? Facing::Right : Facing::Left;
            if (hero().facing != want && std::fabs(dx) > 6.0f) in.moveX = sign(want) * 0.2f;
            return in;
        }
        if (nearFlyer() == nullptr) waitedForFlyer_ = 0;
        int at = here();
        if (at < 0) {
            // Standing somewhere the map has no spot for (a corner pixel):
            // step toward the nearest spot.
            int n = nearestNode(hero().position());
            in.moveX = map_->nodes()[static_cast<std::size_t>(n)].feet().x > hero().position().x ? 1.0f : -1.0f;
            return in;
        }
        if (g.kind == RouteGoal::Kind::Rest && at == goalTarget(g)) {
            in.moveY = -1.0f;
            in.upPressed = true;
            return in;
        }
        if (plan_.empty() || step_ >= plan_.size() || plan_[step_].from != at) {
            int target = goalTarget(g);
            if (target == -3) return in;
            plan_ = target == at ? std::vector<TraversalMove>{} : map_->path(at, target);
            step_ = 0;
            if (plan_.empty()) {
                // Already there (a pickup collects when walked over).
                if (target >= 0) {
                    float tx = map_->nodes()[static_cast<std::size_t>(target)].feet().x;
                    float dx = tx - hero().position().x;
                    if (std::fabs(dx) > 2.0f) in.moveX = dx > 0.0f ? 1.0f : -1.0f;
                }
                return in;
            }
            ++replans_;
        }
        const TraversalMove& m = plan_[step_];
        if (m.kind == TraversalMove::Kind::Walk) {
            // Walk the whole run of walk moves at once; stop only where the
            // next leap starts.
            std::size_t j = step_;
            while (j + 1 < plan_.size() && plan_[j + 1].kind == TraversalMove::Kind::Walk) ++j;
            bool leapNext = j + 1 < plan_.size();
            float tx = leapNext ? plan_[j + 1].startX : map_->nodes()[static_cast<std::size_t>(plan_[j].to)].feet().x;
            if (leapNext && plan_[j + 1].kind == TraversalMove::Kind::Exit && !plan_[j + 1].jump &&
                plan_[j + 1].dashAt < 0) {
                in.moveX = static_cast<float>(plan_[j + 1].dir);
                return in;
            }
            if (approach(in, tx, leapNext ? 2.0f : 5.0f)) {
                // Arrived: the walk moves are done.
                int now = here();
                step_ = j + 1;
                if (step_ < plan_.size() && plan_[step_].from != now) plan_.clear();
            }
            return in;
        }
        if (m.kind == TraversalMove::Kind::Exit && !m.jump && m.dashAt < 0) {
            in.moveX = static_cast<float>(m.dir);
            return in;
        }
        // A leap: line up on the take-off spot, settle, then go.
        if (!approach(in, m.startX, 2.0f)) return in;
        phase_ = Phase::Fly;
        flyT_ = 0;
        airborne_ = false;
        move_ = m;
        {
            std::string to = m.to >= 0 ? std::to_string(static_cast<int>(map_->nodes()[static_cast<std::size_t>(m.to)].feet().x)) + "," +
                                             std::to_string(static_cast<int>(map_->nodes()[static_cast<std::size_t>(m.to)].feet().y))
                                       : std::string("exit");
            note("leap kind " + std::to_string(static_cast<int>(m.kind)) + " to " + to + " delay " + std::to_string(m.delay) +
                 " rel " + std::to_string(m.release) + " dash " + std::to_string(m.dashAt));
        }
        return fly();
    }

    // Walks toward x; true once there and nearly still.
    bool approach(InputFrame& in, float x, float tolerance) {
        float dx = x - hero().position().x;
        float vx = hero().body.velocity.x;
        float stop = vx * vx / (2.0f * tuning::move::kGroundDecel) + 0.5f;
        if (std::fabs(dx) <= tolerance && std::fabs(vx) < 25.0f) return true;
        if (std::fabs(dx) > tolerance && !(std::fabs(dx) < stop && dx * vx > 0.0f)) in.moveX = dx > 0.0f ? 1.0f : -1.0f;
        return false;
    }

    InputFrame fly() {
        InputFrame in;
        const TraversalMove& m = move_;
        int t = flyT_++;
        bool jump = m.kind == TraversalMove::Kind::Jump || (m.kind == TraversalMove::Kind::Exit && m.jump);
        if (jump) {
            if (t == 0) press(in);
            else in.jumpHeld = prevJumpHeld_;
        }
        bool pushing = t >= m.delay && (m.release < 0 || t < m.delay + m.release);
        in.moveX = pushing ? static_cast<float>(m.dir) : 0.0f;
        if (m.dashAt >= 0 && t == m.dashAt) {
            in.dashPressed = true;
            in.moveX = static_cast<float>(m.dir);
        }
        Vec2 p = hero().position();
        if (m.kind == TraversalMove::Kind::Exit) {
            in.moveX = static_cast<float>(m.dir);
        } else if (m.to >= 0 && t > 2) {
            // Once at or above the landing's floor (or falling onto it),
            // steer for the middle of the landing spot.
            Vec2 target = map_->nodes()[static_cast<std::size_t>(m.to)].feet();
            bool over = p.y <= target.y + 1.0f || m.kind == TraversalMove::Kind::Drop;
            bool rising = hero().body.velocity.y < 0.0f;
            if (over && !(rising && p.y > target.y - 4.0f && m.kind == TraversalMove::Kind::Jump && t < m.delay)) {
                float dx = target.x - p.x;
                in.moveX = std::fabs(dx) > 3.0f ? (dx > 0.0f ? 1.0f : -1.0f) : 0.0f;
                if (m.dashAt >= 0 && t == m.dashAt) in.moveX = static_cast<float>(m.dir);
            }
        }
        // A drop walks off slowly, so wait for the hero to leave the ground first.
        if (!hero().body.grounded) airborne_ = true;
        bool landed = t > 2 && airborne_ && hero().body.grounded;
        if (landed || t > 360) {
            phase_ = Phase::Ground;
            in.jumpHeld = false;
            int now = map_->nodeAt(p);
            note(now == m.to ? "landed" : "missed");
            if (now == m.to) ++step_;
            else plan_.clear();
        }
        return in;
    }

    enum class Phase { Ground, Fly };

    World& w_;
    bool dash_;
    std::vector<RouteLeg> legs_;
    std::size_t leg_ = 0, goal_ = 0;
    std::unique_ptr<TraversalMap> map_;
    std::string mapRoom_;
    std::vector<TraversalMove> plan_;
    std::size_t step_ = 0;
    TraversalMove move_;
    Phase phase_ = Phase::Ground;
    int flyT_ = 0;
    bool airborne_ = false;
    int attackCooldown_ = 0;
    int replans_ = 0;
    int restTicks_ = 0;
    bool rested_ = false;
    bool prevJumpHeld_ = false;
    int deaths0_ = 0;
    int lastHp_ = 99;
    int waitedForFlyer_ = 0;
    int tick_ = 0;
    std::vector<InputFrame> frames_;
};

// The frames as a `--script` file (core/ScriptedInput.hpp): one line per
// key going down or up, taps for the one-tick edges.
inline std::string toScript(const std::vector<InputFrame>& frames, const std::string& header) {
    std::ostringstream out;
    out << header;
    InputFrame prev;
    for (std::size_t i = 0; i < frames.size(); ++i) {
        const InputFrame& f = frames[i];
        auto line = [&](const char* op, const char* key) { out << i << ' ' << op << ' ' << key << '\n'; };
        if (prev.moveX < 0.0f && f.moveX >= 0.0f) line("up", "left");
        if (prev.moveX > 0.0f && f.moveX <= 0.0f) line("up", "right");
        if (f.moveX < 0.0f && prev.moveX >= 0.0f) line("down", "left");
        if (f.moveX > 0.0f && prev.moveX <= 0.0f) line("down", "right");
        if (prev.jumpHeld && !f.jumpHeld) line("up", "jump");
        if (f.jumpPressed) line("down", "jump");
        if (prev.healHeld && !f.healHeld) line("up", "heal");
        if (f.healHeld && !prev.healHeld) line("down", "heal");
        if (f.attackPressed) line("tap", "attack");
        if (f.dashPressed) line("tap", "dash");
        if (f.upPressed) line("tap", "up");
        prev = f;
    }
    out << frames.size() + 60 << " quit\n";
    return out.str();
}

}  // namespace ss::test
