#pragma once

#include <map>
#include <string>

#include "combat/FrameData.hpp"

namespace ss {

class ContentDb;

// Frame data for every attack, built once from the `attacks` and
// `attack_hitboxes` rows and shared by reference.
class AttackLibrary {
public:
    AttackLibrary() = default;
    explicit AttackLibrary(const ContentDb& db);

    const FrameData* find(const std::string& id) const;
    const FrameData& get(const std::string& id) const;  // throws ContentError
    void add(FrameData data) { frames_[data.id] = std::move(data); }

private:
    std::map<std::string, FrameData> frames_;
};

}  // namespace ss
