#pragma once

#include <map>
#include <string>

#include "components/Animator.hpp"

namespace ss {

class AssetCache;

// Builds and owns one AnimSet per sprite set key ("hero", "luizmelo.goblin").
// Frame sizes, frame rates and pivots are measured from the source sheets.
class SpriteLibrary {
public:
    explicit SpriteLibrary(AssetCache& assets);
    const AnimSet* find(const std::string& key) const;

private:
    std::map<std::string, AnimSet> sets_;
};

}  // namespace ss
