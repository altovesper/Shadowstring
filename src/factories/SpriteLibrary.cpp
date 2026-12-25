#include "factories/SpriteLibrary.hpp"

#include <algorithm>

#include "core/AssetCache.hpp"
#include "raylib.h"

namespace ss {
namespace {

AnimClip strip(AssetCache& assets, const std::string& path, int frameW, int frameH, float fps, bool loop, Vec2 pivot) {
    AnimClip c;
    c.texture = assets.texture(path);
    c.frameW = frameW;
    c.frameH = frameH;
    c.frameCount = c.texture != nullptr && c.texture->width > 0 ? c.texture->width / frameW : 0;
    c.ticksPerFrame = std::max(1, static_cast<int>(120.0f / fps + 0.5f));
    c.loop = loop;
    c.pivot = pivot;
    return c;
}

}  // namespace

SpriteLibrary::SpriteLibrary(AssetCache& assets) {
    {
        // Hero Knight (LuizMelo, CC0): 180 x 180 frames, feet at (93, 114).
        const std::string dir = "assets/hero/hero-knight/Sprites/";
        const Vec2 pivot{93.0f, 114.0f};
        AnimSet s;
        s[AnimId::Idle] = strip(assets, dir + "Idle.png", 180, 180, 10.0f, true, pivot);
        s[AnimId::Run] = strip(assets, dir + "Run.png", 180, 180, 13.0f, true, pivot);
        // Measured from the strip: the leading foot is lowest on frames 3 and 7.
        s[AnimId::Run].contactFrames = {3, 7};
        s[AnimId::Jump] = strip(assets, dir + "Jump.png", 180, 180, 12.0f, true, pivot);
        s[AnimId::Fall] = strip(assets, dir + "Fall.png", 180, 180, 12.0f, true, pivot);
        s[AnimId::Attack1] = strip(assets, dir + "Attack1.png", 180, 180, 30.0f, false, pivot);
        s[AnimId::Attack2] = strip(assets, dir + "Attack2.png", 180, 180, 30.0f, false, pivot);
        s[AnimId::Hurt] = strip(assets, dir + "Take Hit.png", 180, 180, 14.0f, false, pivot);
        s[AnimId::Death] = strip(assets, dir + "Death.png", 180, 180, 10.0f, false, pivot);
        // Dash comes from Hero Knight 2, recoloured to the Hero Knight palette
        // and scaled by 4/3 to the same figure height (tools/derive_hero_dash.py):
        // 187 x 187 frames, feet at (88, 103).
        s[AnimId::Dash] = strip(assets, "assets/derived/hero-dash.png", 187, 187, 30.0f, true, {88.0f, 103.0f});
        // The third hit of the ground combo is Hero Knight 2's spin slash,
        // derived the same way (tools/derive_hero_dash.py).
        s[AnimId::Attack3] = strip(assets, "assets/derived/hero-spin.png", 187, 187, 30.0f, false, {88.0f, 103.0f});
        // Resting at a fire: the first four frames of the death strip end on a
        // kneel with the sword planted, so the clip stops there and holds.
        s[AnimId::Rest] = strip(assets, dir + "Death.png", 180, 180, 9.0f, false, pivot);
        s[AnimId::Rest].frameCount = std::min(4, s[AnimId::Rest].frameCount);
        sets_["hero"] = s;
    }
    const std::string monsters = "assets/enemies/monsters-creatures-fantasy/Monsters_Creatures_Fantasy/Monsters_Creatures_Fantasy/";
    for (const auto& [key, folder] : {std::pair{"luizmelo.goblin", "Goblin"}, std::pair{"luizmelo.mushroom", "Mushroom"}}) {
        // Monsters Creatures Fantasy (LuizMelo, CC0): 150 x 150 frames, feet at (75, 101).
        const std::string dir = monsters + folder + "/";
        const Vec2 pivot{75.0f, 101.0f};
        AnimSet s;
        s[AnimId::Idle] = strip(assets, dir + "Idle.png", 150, 150, 8.0f, true, pivot);
        s[AnimId::Run] = strip(assets, dir + "Run.png", 150, 150, 12.0f, true, pivot);
        s[AnimId::Attack1] = strip(assets, dir + "Attack.png", 150, 150, 12.0f, false, pivot);
        s[AnimId::Hurt] = strip(assets, dir + "Take Hit.png", 150, 150, 18.0f, false, pivot);
        s[AnimId::Death] = strip(assets, dir + "Death.png", 150, 150, 9.0f, false, pivot);
        sets_[key] = s;
    }
    {
        // Flying Eye from the same pack: 150 x 150 frames. It has no feet, so
        // the pivot puts the eye's centre 15 px above the actor's anchor.
        const std::string dir = monsters + "Flying eye/";
        const Vec2 pivot{77.0f, 91.0f};
        AnimSet s;
        s[AnimId::Idle] = strip(assets, dir + "Flight.png", 150, 150, 12.0f, true, pivot);
        s[AnimId::Run] = strip(assets, dir + "Flight.png", 150, 150, 14.0f, true, pivot);
        s[AnimId::Attack1] = strip(assets, dir + "Attack.png", 150, 150, 12.0f, false, pivot);
        s[AnimId::Hurt] = strip(assets, dir + "Take Hit.png", 150, 150, 18.0f, false, pivot);
        s[AnimId::Death] = strip(assets, dir + "Death.png", 150, 150, 8.0f, false, pivot);
        sets_["luizmelo.flying_eye"] = s;
    }
    {
        // Evil Wizard 2 (LuizMelo, CC0): 250 x 250 frames, feet at (132, 167),
        // a figure about 95 px tall, near twice the hero.
        const std::string dir = "assets/bosses/evil-wizard-2/Sprites/";
        const Vec2 pivot{132.0f, 167.0f};
        AnimSet s;
        s[AnimId::Idle] = strip(assets, dir + "Idle.png", 250, 250, 8.0f, true, pivot);
        s[AnimId::Run] = strip(assets, dir + "Run.png", 250, 250, 10.0f, true, pivot);
        s[AnimId::Fall] = strip(assets, dir + "Fall.png", 250, 250, 4.0f, true, pivot);
        s[AnimId::Attack1] = strip(assets, dir + "Attack1.png", 250, 250, 12.0f, false, pivot);
        s[AnimId::Attack2] = strip(assets, dir + "Attack2.png", 250, 250, 12.0f, false, pivot);
        s[AnimId::Hurt] = strip(assets, dir + "Take hit.png", 250, 250, 12.0f, false, pivot);
        s[AnimId::Death] = strip(assets, dir + "Death.png", 250, 250, 7.0f, false, pivot);
        sets_["luizmelo.evil_wizard_2"] = s;
    }
    // Evil Wizard 3 (LuizMelo, CC0): the projectile strip, 4 frames of 50 x 50.
    textures_["luizmelo.evil_wizard_3.bolt"] = assets.texture("assets/bosses/evil-wizard-3/Sprites/Projectile/Moving.png");
}

const Texture2D* SpriteLibrary::texture(const std::string& key) const {
    auto it = textures_.find(key);
    return it == textures_.end() ? nullptr : it->second;
}

const AnimSet* SpriteLibrary::find(const std::string& key) const {
    auto it = sets_.find(key);
    return it == sets_.end() ? nullptr : &it->second;
}

}  // namespace ss
