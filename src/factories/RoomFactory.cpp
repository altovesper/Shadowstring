#include "factories/RoomFactory.hpp"

#include "core/Random.hpp"
#include "data/ContentDb.hpp"
#include "factories/EntityFactory.hpp"

namespace ss {

std::unique_ptr<Room> RoomFactory::build(const std::string& roomId) const {
    const RoomData* data = db_.room(roomId);
    if (data == nullptr) throw ContentError("rooms row '" + roomId + "' is missing");
    Tilemap tiles = Tilemap::fromRows(data->tiles);
    std::uint32_t seed = 0;
    for (char c : roomId) seed = seed * 31u + static_cast<std::uint8_t>(c);
    tiles.buildVisuals(seed);
    for (const RoomLinkRow& link : data->links)
        if (link.edge == LinkEdge::Left || link.edge == LinkEdge::Right)
            tiles.setEdgeOpen(link.edge == LinkEdge::Right, link.spanFrom, link.spanTo, true);
    auto room = std::make_unique<Room>(*data, std::move(tiles));
    for (const SpawnRow& row : data->spawns)
        if (auto e = entities_.create(row)) room->spawn(std::move(e));
    return room;
}

}  // namespace ss
