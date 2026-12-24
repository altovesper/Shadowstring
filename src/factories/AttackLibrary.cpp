#include "factories/AttackLibrary.hpp"

#include "data/ContentDb.hpp"

namespace ss {

AttackLibrary::AttackLibrary(const ContentDb& db) {
    for (const auto& [id, row] : db.attacks()) {
        FrameData f;
        f.id = id;
        f.startup = row.startupTicks;
        f.active = row.activeTicks;
        f.recovery = row.recoveryTicks;
        f.cancelTick = row.cancelTick.value_or(-1);
        f.damage = row.damage;
        f.knockbackX = row.knockbackX;
        f.knockbackY = row.knockbackY;
        f.hitStop = row.hitStopTicks;
        f.trauma = row.shakeTrauma;
        f.telegraph = row.telegraph;
        for (const HitboxRow& h : row.hitboxes) f.boxes.push_back({h.fromTick, h.toTick, h.box});
        frames_[id] = std::move(f);
    }
}

const FrameData* AttackLibrary::find(const std::string& id) const {
    auto it = frames_.find(id);
    return it == frames_.end() ? nullptr : &it->second;
}

const FrameData& AttackLibrary::get(const std::string& id) const {
    if (const FrameData* f = find(id)) return *f;
    throw ContentError("attacks row '" + id + "' is missing");
}

}  // namespace ss
