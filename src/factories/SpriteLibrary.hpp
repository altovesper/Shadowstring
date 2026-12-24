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
    // Loose sheets that are not animation sets (the boss bolt strip).
    const Texture2D* texture(const std::string& key) const;

private:
    std::map<std::string, AnimSet> sets_;
    std::map<std::string, const Texture2D*> textures_;
};

}  // namespace ss
