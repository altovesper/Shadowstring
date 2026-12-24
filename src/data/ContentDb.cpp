#include "data/ContentDb.hpp"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>

#include <nlohmann/json.hpp>

namespace ss {
namespace {

using json = nlohmann::json;

[[noreturn]] void fail(const std::string& table, const std::string& row, const std::string& message) {
    throw ContentError(table + " row '" + row + "': " + message);
}

template <typename T>
T req(const json& j, const char* field, const std::string& table, const std::string& row) {
    auto it = j.find(field);
    if (it == j.end() || it->is_null()) fail(table, row, std::string("missing required column `") + field + "`");
    try {
        return it->get<T>();
    } catch (const json::exception&) {
        fail(table, row, std::string("column `") + field + "` has the wrong type");
    }
}

template <typename T>
T opt(const json& j, const char* field, T fallback) {
    auto it = j.find(field);
    if (it == j.end() || it->is_null()) return fallback;
    return it->get<T>();
}

std::string optString(const json& j, const char* field) {
    auto it = j.find(field);
    if (it == j.end() || it->is_null()) return {};
    return it->get<std::string>();
}

Rect parseRect(const json& j, const std::string& table, const std::string& row, const char* field) {
    auto it = j.find(field);
    if (it == j.end() || !it->is_array() || it->size() != 4)
        fail(table, row, std::string("column `") + field + "` must be [x, y, w, h]");
    return {(*it)[0].get<float>(), (*it)[1].get<float>(), (*it)[2].get<float>(), (*it)[3].get<float>()};
}

template <typename E, std::size_t N>
E parseEnum(const std::string& value, const std::array<const char*, N>& names, const std::string& table,
            const std::string& row, const char* field) {
    for (std::size_t i = 0; i < N; ++i)
        if (value == names[i]) return static_cast<E>(i);
    std::string allowed;
    for (const char* n : names) allowed += std::string(allowed.empty() ? "" : ", ") + n;
    fail(table, row, std::string("column `") + field + "` is '" + value + "', expected one of: " + allowed);
}

constexpr std::array<const char*, 5> kSpawnKinds{"enemy", "boss", "pickup", "campfire", "hazard"};
constexpr std::array<const char*, 3> kRespawn{"on_rest", "never", "on_enter"};
constexpr std::array<const char*, 5> kBehaviors{"patrol", "chase", "flyer", "ambush", "turret"};
constexpr std::array<const char*, 5> kTelegraphs{"none", "flash", "shadow_grow", "floor_glow", "sound"};
constexpr std::array<const char*, 2> kBlend{"alpha", "additive"};
constexpr std::array<const char*, 5> kEdges{"left", "right", "top", "bottom", "door"};
constexpr std::array<const char*, 2> kFacing{"left", "right"};

json readJsonFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw ContentError("cannot open content file " + path);
    std::stringstream ss;
    ss << in.rdbuf();
    try {
        return json::parse(ss.str());
    } catch (const json::parse_error& e) {
        throw ContentError(path + ": " + e.what());
    }
}

}  // namespace

Color8 parseColor(const std::string& hex) {
    std::string h = hex;
    if (!h.empty() && h[0] == '#') h.erase(0, 1);
    if (h.size() != 6 && h.size() != 8) throw ContentError("color '" + hex + "' must be #RRGGBB or #RRGGBBAA");
    auto byte = [&](std::size_t i) {
        return static_cast<std::uint8_t>(std::strtoul(h.substr(i, 2).c_str(), nullptr, 16));
    };
    return {byte(0), byte(2), byte(4), h.size() == 8 ? byte(6) : std::uint8_t{255}};
}

RoomData parseRoom(const json& doc) {
    RoomData room;
    const std::string table = "rooms";
    const json& r = doc.at("room");
    RoomRow& row = room.row;
    row.id = req<std::string>(r, "id", table, "?");
    row.areaId = req<std::string>(r, "area_id", table, row.id);
    row.backdropId = req<std::string>(r, "backdrop_id", table, row.id);
    row.ldtkIid = optString(r, "ldtk_iid");
    row.widthTiles = req<int>(r, "width_tiles", table, row.id);
    row.heightTiles = req<int>(r, "height_tiles", table, row.id);
    row.mapX = opt(r, "map_x", 0);
    row.mapY = opt(r, "map_y", 0);
    row.isArena = opt(r, "is_arena", false);
    row.isDark = opt(r, "is_dark", false);
    row.keyLightX = opt(r, "key_light_x", 0);
    row.keyLightY = opt(r, "key_light_y", 0);
    row.keyLightColor = parseColor(opt<std::string>(r, "key_light_color", "#FFFFFF"));
    row.keyLightRadius = opt(r, "key_light_radius", 64);

    room.tiles = req<std::vector<std::string>>(doc, "tiles", table, row.id);
    if (static_cast<int>(room.tiles.size()) != row.heightTiles)
        fail(table, row.id, "tiles has " + std::to_string(room.tiles.size()) + " rows, height_tiles says " +
                                std::to_string(row.heightTiles));
    for (std::size_t y = 0; y < room.tiles.size(); ++y) {
        const std::string& line = room.tiles[y];
        if (static_cast<int>(line.size()) != row.widthTiles)
            fail(table, row.id, "tile row " + std::to_string(y) + " is " + std::to_string(line.size()) +
                                    " wide, width_tiles says " + std::to_string(row.widthTiles));
        if (line.find_first_not_of(".#") != std::string::npos)
            fail(table, row.id, "tile row " + std::to_string(y) + " may only contain '.' and '#'");
    }

    for (const json& l : doc.value("room_links", json::array())) {
        RoomLinkRow link;
        link.id = req<std::string>(l, "id", "room_links", "?");
        link.roomId = row.id;
        link.edge = parseEnum<LinkEdge>(req<std::string>(l, "edge", "room_links", link.id), kEdges, "room_links",
                                        link.id, "edge");
        link.spanFrom = req<int>(l, "span_from", "room_links", link.id);
        link.spanTo = req<int>(l, "span_to", "room_links", link.id);
        link.targetRoomId = req<std::string>(l, "target_room_id", "room_links", link.id);
        link.targetLinkId = req<std::string>(l, "target_link_id", "room_links", link.id);
        link.requiredAbilityId = optString(l, "required_ability_id");
        link.requiredBosses = opt(l, "required_bosses", 0);
        link.oneWay = opt(l, "one_way", false);
        room.links.push_back(std::move(link));
    }

    for (const json& s : doc.value("entity_spawns", json::array())) {
        SpawnRow sp;
        const std::string t = "entity_spawns";
        sp.id = req<std::string>(s, "id", t, "?");
        sp.roomId = opt<std::string>(s, "room_id", row.id);
        if (sp.roomId != row.id) fail(t, sp.id, "room_id '" + sp.roomId + "' does not match the room file " + row.id);
        sp.kind = parseEnum<SpawnKind>(req<std::string>(s, "kind", t, sp.id), kSpawnKinds, t, sp.id, "kind");
        sp.enemyTypeId = optString(s, "enemy_type_id");
        sp.bossId = optString(s, "boss_id");
        sp.pickupId = optString(s, "pickup_id");
        sp.x = req<float>(s, "x", t, sp.id);
        sp.y = req<float>(s, "y", t, sp.id);
        sp.facing = parseEnum<int>(opt<std::string>(s, "facing", "right"), kFacing, t, sp.id, "facing") == 0
                        ? Facing::Left
                        : Facing::Right;
        sp.respawn = parseEnum<RespawnRule>(opt<std::string>(s, "respawn", "on_rest"), kRespawn, t, sp.id, "respawn");
        if (s.contains("patrol_px") && !s["patrol_px"].is_null()) sp.patrolPx = s["patrol_px"].get<int>();

        // R5: exactly the foreign key that matches the kind is filled.
        bool e = !sp.enemyTypeId.empty(), b = !sp.bossId.empty(), p = !sp.pickupId.empty();
        switch (sp.kind) {
            case SpawnKind::Enemy:
                if (!e || b || p) fail(t, sp.id, "kind enemy needs enemy_type_id and no boss_id or pickup_id");
                break;
            case SpawnKind::Boss:
                if (!b || e || p) fail(t, sp.id, "kind boss needs boss_id and no other foreign key");
                break;
            case SpawnKind::Pickup:
                if (!p || e || b) fail(t, sp.id, "kind pickup needs pickup_id and no other foreign key");
                break;
            case SpawnKind::Campfire:
            case SpawnKind::Hazard:
                if (e || b || p) fail(t, sp.id, "kind campfire or hazard takes no foreign key");
                break;
        }
        float maxX = static_cast<float>(row.widthTiles * 16);
        float maxY = static_cast<float>(row.heightTiles * 16);
        if (sp.x < 0 || sp.y < 0 || sp.x >= maxX || sp.y > maxY) fail(t, sp.id, "position lies outside the room");
        int tx = static_cast<int>(sp.x) / 16;
        int ty = static_cast<int>(sp.y - 1.0f) / 16;
        if (ty >= 0 && ty < row.heightTiles && room.tiles[ty][tx] == '#')
            fail(t, sp.id, "position is inside a solid tile; move it above the floor");
        room.spawns.push_back(std::move(sp));
    }
    return room;
}

ContentDb ContentDb::loadFromDirectory(const std::string& root) {
    ContentDb db;
    db.addAreas(readJsonFile(root + "areas.json"));
    db.addBackdrops(readJsonFile(root + "backdrops.json"));
    db.addAttacks(readJsonFile(root + "attacks.json"));
    db.addEnemyTypes(readJsonFile(root + "enemy_types.json"));
    for (const json& roomFile : readJsonFile(root + "areas.json").value("room_files", json::array()))
        db.addRoom(readJsonFile(root + roomFile.get<std::string>()));
    db.validate();
    return db;
}

void ContentDb::addAreas(const json& doc) {
    for (const json& a : doc.at("areas")) {
        AreaRow row;
        row.id = req<std::string>(a, "id", "areas", "?");
        row.nameId = req<std::string>(a, "name_id", "areas", row.id);
        row.nameEn = req<std::string>(a, "name_en", "areas", row.id);
        row.sortOrder = req<int>(a, "sort_order", "areas", row.id);
        row.isHub = opt(a, "is_hub", false);
        row.musicTrack = optString(a, "music_track");
        row.paletteLut = req<std::string>(a, "palette_lut", "areas", row.id);
        auto colors = req<std::vector<std::string>>(a, "palette", "areas", row.id);
        if (colors.size() != 8) fail("areas", row.id, "palette must list exactly 8 levels");
        for (std::size_t i = 0; i < 8; ++i) row.palette[i] = parseColor(colors[i]);
        row.fogColor = parseColor(opt<std::string>(a, "fog_color", "#000000"));
        row.fogOpacity = opt(a, "fog_opacity", 0.0f);
        if (!areas_.emplace(row.id, row).second) fail("areas", row.id, "duplicate primary key");
    }
}

void ContentDb::addBackdrops(const json& doc) {
    for (const json& b : doc.at("backdrops")) {
        BackdropRow row;
        row.id = req<std::string>(b, "id", "backdrops", "?");
        row.areaId = req<std::string>(b, "area_id", "backdrops", row.id);
        row.fogColor = parseColor(req<std::string>(b, "fog_color", "backdrops", row.id));
        row.fogDensity = req<float>(b, "fog_density", "backdrops", row.id);
        row.lightFlicker = opt(b, "light_flicker", 0.0f);
        for (const json& l : b.at("parallax_layers")) {
            ParallaxLayerRow layer;
            const std::string t = "parallax_layers";
            layer.id = req<std::string>(l, "id", t, "?");
            layer.backdropId = row.id;
            layer.zOrder = req<int>(l, "z_order", t, layer.id);
            layer.texture = req<std::string>(l, "texture", t, layer.id);
            layer.depthX = req<float>(l, "depth_x", t, layer.id);
            layer.depthY = opt(l, "depth_y", layer.depthX * 0.5f);
            layer.offsetY = opt(l, "offset_y", 0);
            layer.repeatX = opt(l, "repeat_x", true);
            layer.driftX = opt(l, "drift_x", 0.0f);
            layer.tint = parseColor(opt<std::string>(l, "tint", "#FFFFFF"));
            layer.blend = parseEnum<BlendMode>(opt<std::string>(l, "blend", "alpha"), kBlend, t, layer.id, "blend");
            layer.srcY = opt(l, "src_y", 0);
            layer.scale = opt(l, "scale", 1);
            layer.blur = opt(l, "blur", false);
            if (layer.scale < 1 || layer.scale > 2) fail(t, layer.id, "scale must be 1 or 2 (integer pixel scaling)");
            row.layers.push_back(std::move(layer));
        }
        std::sort(row.layers.begin(), row.layers.end(),
                  [](const ParallaxLayerRow& a, const ParallaxLayerRow& b) { return a.zOrder < b.zOrder; });
        if (!backdrops_.emplace(row.id, row).second) fail("backdrops", row.id, "duplicate primary key");
    }
}

void ContentDb::addAttacks(const json& doc) {
    for (const json& a : doc.at("attacks")) {
        AttackRow row;
        const std::string t = "attacks";
        row.id = req<std::string>(a, "id", t, "?");
        row.startupTicks = req<int>(a, "startup_ticks", t, row.id);
        row.activeTicks = req<int>(a, "active_ticks", t, row.id);
        row.recoveryTicks = req<int>(a, "recovery_ticks", t, row.id);
        if (a.contains("cancel_tick") && !a["cancel_tick"].is_null()) row.cancelTick = a["cancel_tick"].get<int>();
        row.damage = req<int>(a, "damage", t, row.id);
        row.knockbackX = opt(a, "knockback_x", 0.0f);
        row.knockbackY = opt(a, "knockback_y", 0.0f);
        row.hitStopTicks = opt(a, "hit_stop_ticks", 0);
        row.shakeTrauma = opt(a, "shake_trauma", 0.0f);
        row.telegraph = parseEnum<Telegraph>(opt<std::string>(a, "telegraph", "none"), kTelegraphs, t, row.id,
                                             "telegraph");
        row.projectileSprite = optString(a, "projectile_sprite");
        row.deflectable = opt(a, "deflectable", false);
        int idx = 0;
        for (const json& h : a.value("attack_hitboxes", json::array())) {
            HitboxRow hb;
            hb.attackId = row.id;
            hb.idx = idx++;
            hb.fromTick = req<int>(h, "from_tick", "attack_hitboxes", row.id);
            hb.toTick = req<int>(h, "to_tick", "attack_hitboxes", row.id);
            hb.box = parseRect(h, "attack_hitboxes", row.id, "box");
            row.hitboxes.push_back(hb);
        }
        if (!attacks_.emplace(row.id, row).second) fail(t, row.id, "duplicate primary key");
    }
}

void ContentDb::addEnemyTypes(const json& doc) {
    for (const json& e : doc.at("enemy_types")) {
        EnemyTypeRow row;
        const std::string t = "enemy_types";
        row.id = req<std::string>(e, "id", t, "?");
        row.nameId = req<std::string>(e, "name_id", t, row.id);
        row.nameEn = req<std::string>(e, "name_en", t, row.id);
        row.spriteSet = req<std::string>(e, "sprite_set", t, row.id);
        row.maxHp = req<int>(e, "max_hp", t, row.id);
        row.contactDamage = req<int>(e, "contact_damage", t, row.id);
        row.attackId = optString(e, "attack_id");
        row.behavior = parseEnum<Behavior>(req<std::string>(e, "behavior", t, row.id), kBehaviors, t, row.id,
                                           "behavior");
        row.moveSpeed = req<float>(e, "move_speed", t, row.id);
        row.aggroRangePx = req<int>(e, "aggro_range_px", t, row.id);
        row.knockbackResist = req<float>(e, "knockback_resist", t, row.id);
        row.shardDrop = opt(e, "shard_drop", 0);
        row.emberPerHit = opt(e, "ember_per_hit", 1);
        row.body = parseRect(e, t, row.id, "body");
        row.hurtbox = parseRect(e, t, row.id, "hurtbox");
        row.attackRangePx = opt(e, "attack_range_px", 32);
        if (row.maxHp < 1 || row.maxHp > 40) fail(t, row.id, "max_hp must be 1 to 40");
        if (row.contactDamage < 0 || row.contactDamage > 2) fail(t, row.id, "contact_damage must be 0 to 2");
        if (row.knockbackResist < 0.0f || row.knockbackResist > 1.0f) fail(t, row.id, "knockback_resist must be 0 to 1");
        if (!enemyTypes_.emplace(row.id, row).second) fail(t, row.id, "duplicate primary key");
    }
}

void ContentDb::addRoom(const json& doc) {
    RoomData room = parseRoom(doc);
    std::string id = room.row.id;
    if (!rooms_.emplace(id, std::move(room)).second) fail("rooms", id, "duplicate primary key");
}

void ContentDb::validate() const {
    // R7: frame data windows.
    for (const auto& [id, a] : attacks_) {
        if (a.startupTicks < 1 || a.activeTicks < 1) fail("attacks", id, "startup and active must be at least 1 tick");
        int activeEnd = a.startupTicks + a.activeTicks;
        int total = activeEnd + a.recoveryTicks;
        if (a.cancelTick && (*a.cancelTick < activeEnd || *a.cancelTick > total))
            fail("attacks", id, "cancel_tick must lie between the end of the active window and the total");
        if (a.hitStopTicks < 0 || a.hitStopTicks > 30) fail("attacks", id, "hit_stop_ticks must be 0 to 30");
        for (const HitboxRow& h : a.hitboxes)
            if (h.fromTick < a.startupTicks || h.toTick > activeEnd || h.fromTick >= h.toTick || h.box.w <= 0 ||
                h.box.h <= 0)
                fail("attack_hitboxes", id + "#" + std::to_string(h.idx),
                     "box must sit inside the active window and have a positive size");
    }
    // R1: foreign keys.
    for (const auto& [id, e] : enemyTypes_)
        if (!e.attackId.empty() && !attacks_.contains(e.attackId))
            fail("enemy_types", id, "attack_id '" + e.attackId + "' does not exist in attacks");
    for (const auto& [id, b] : backdrops_) {
        if (!areas_.contains(b.areaId)) fail("backdrops", id, "area_id '" + b.areaId + "' does not exist");
        // R10: at least five layers behind the play layer and one in front,
        // unique z_order, depth never decreasing with z_order.
        int behind = 0, front = 0;
        std::set<int> z;
        float lastDepth = -1.0f;
        for (const ParallaxLayerRow& l : b.layers) {
            if (!z.insert(l.zOrder).second) fail("parallax_layers", l.id, "z_order is not unique in its backdrop");
            if (l.depthX < lastDepth) fail("parallax_layers", l.id, "depth_x decreases while z_order rises");
            lastDepth = l.depthX;
            if (l.depthX < 1.0f) ++behind;
            if (l.depthX > 1.0f) ++front;
        }
        if (behind < 5 || front < 1)
            fail("backdrops", id, "needs at least 5 layers behind (depth_x < 1) and 1 in front (depth_x > 1)");
    }
    for (const auto& [id, r] : rooms_) {
        if (!areas_.contains(r.row.areaId)) fail("rooms", id, "area_id '" + r.row.areaId + "' does not exist");
        if (!backdrops_.contains(r.row.backdropId))
            fail("rooms", id, "backdrop_id '" + r.row.backdropId + "' does not exist");
        // R13: at least one screen.
        if (r.row.widthTiles < 30 || r.row.heightTiles < 17) fail("rooms", id, "must be at least 30 x 17 tiles");
        std::set<std::string> spawnIds;
        for (const SpawnRow& s : r.spawns) {
            if (!spawnIds.insert(s.id).second) fail("entity_spawns", s.id, "duplicate primary key");
            if (s.kind == SpawnKind::Enemy && !enemyTypes_.contains(s.enemyTypeId))
                fail("entity_spawns", s.id, "enemy_type_id '" + s.enemyTypeId + "' does not exist");
            if (s.kind == SpawnKind::Boss && !r.row.isArena)
                fail("entity_spawns", s.id, "a boss can only spawn in an arena room");
        }
    }
}

const AreaRow* ContentDb::area(const std::string& id) const {
    auto it = areas_.find(id);
    return it == areas_.end() ? nullptr : &it->second;
}
const BackdropRow* ContentDb::backdrop(const std::string& id) const {
    auto it = backdrops_.find(id);
    return it == backdrops_.end() ? nullptr : &it->second;
}
const AttackRow* ContentDb::attack(const std::string& id) const {
    auto it = attacks_.find(id);
    return it == attacks_.end() ? nullptr : &it->second;
}
const EnemyTypeRow* ContentDb::enemyType(const std::string& id) const {
    auto it = enemyTypes_.find(id);
    return it == enemyTypes_.end() ? nullptr : &it->second;
}
const RoomData* ContentDb::room(const std::string& id) const {
    auto it = rooms_.find(id);
    return it == rooms_.end() ? nullptr : &it->second;
}

}  // namespace ss
