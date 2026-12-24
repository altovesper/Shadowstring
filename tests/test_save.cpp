#include <doctest/doctest.h>

#include "data/SaveCodec.hpp"
#include "data/SaveSystem.hpp"

using namespace ss;

namespace {

SaveData sample() {
    SaveData d;
    d.savedAt = 1798000000;
    d.playTimeMs = 754321;
    d.lastCampfireId = "spawn.wood_05.campfire";
    d.hp = 3;
    d.ember = 6;
    d.shards = 1204;
    d.deaths = 4;
    d.completionPct = 23;
    d.set(FlagKind::Ability, "ability.dash");
    d.set(FlagKind::BossDefeated, "boss.hexer");
    d.set(FlagKind::RoomVisited, "room.camp_01");
    d.set(FlagKind::RoomVisited, "room.wood_02");
    d.set(FlagKind::PickupTaken, "spawn.wood_02.charm");
    d.shade = SaveShade{"room.wood_04", 312.5f, 304.0f, 87};
    return d;
}

}  // namespace

TEST_CASE("crc32 matches the reference value") {
    const char* text = "123456789";
    CHECK(crc32(reinterpret_cast<const std::uint8_t*>(text), 9) == 0xCBF43926u);
}

TEST_CASE("a save survives a round trip through the codec") {
    SaveData d = sample();
    Bytes bytes = SaveCodec::encode(d);
    SaveCodec::Result r = SaveCodec::decode(bytes);
    REQUIRE(r.data);
    CHECK(r.error == SaveCodec::Error::None);
    CHECK(r.versionRead == kSaveFormatVersion);
    CHECK(*r.data == d);
}

TEST_CASE("one flipped byte fails the checksum") {
    Bytes bytes = SaveCodec::encode(sample());
    bytes[20] ^= 0x10;
    SaveCodec::Result r = SaveCodec::decode(bytes);
    CHECK_FALSE(r.data);
    CHECK(r.error == SaveCodec::Error::BadChecksum);
}

TEST_CASE("files that are not saves are refused, never crash") {
    CHECK(SaveCodec::decode({}).error == SaveCodec::Error::TooShort);
    Bytes junk(64, 0x41);
    CHECK(SaveCodec::decode(junk).error == SaveCodec::Error::BadMagic);
}

TEST_CASE("a file from a newer build is refused") {
    Bytes bytes = SaveCodec::encode(sample());
    bytes[4] = 9;  // version 9
    // Re-seal the checksum so only the version is wrong.
    std::uint32_t c = crc32(bytes.data(), bytes.size() - 4);
    for (int i = 0; i < 4; ++i) bytes[bytes.size() - 4 + static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(c >> (8 * i));
    CHECK(SaveCodec::decode(bytes).error == SaveCodec::Error::FutureVersion);
}

TEST_CASE("version 1 files load through the migration") {
    SaveData d = sample();
    Bytes v1 = SaveCodec::encodeV1(d);
    SaveCodec::Result r = SaveCodec::decode(v1);
    REQUIRE(r.data);
    CHECK(r.versionRead == 1);
    CHECK(r.data->formatVersion == 2);
    CHECK_FALSE(r.data->shade);  // v1 had no Bayang block
    CHECK(r.data->shards == d.shards);
    CHECK(r.data->flags == d.flags);
    // Completion is derived from the flags: 1 boss, 1 ability, 2 rooms.
    CHECK(r.data->completionPct == 20 + 10 + 2);
}

TEST_CASE("the migration is a pure function of the old data") {
    SaveData a = sample();
    a.formatVersion = 1;
    CHECK(migrateV1ToV2(a) == migrateV1ToV2(a));
    CHECK(migrateV1ToV2(a).formatVersion == 2);
}

TEST_CASE("slots save and load, three of them, independently") {
    auto mem = std::make_unique<MemoryStorage>();
    SaveSystem saves(std::move(mem));
    CHECK(saves.load(1).status == SaveSystem::Status::Empty);
    SaveData a = sample();
    SaveData b = sample();
    b.shards = 5;
    REQUIRE(saves.save(1, a));
    REQUIRE(saves.save(3, b));
    CHECK(saves.load(1).data->shards == 1204);
    CHECK(saves.load(2).status == SaveSystem::Status::Empty);
    CHECK(saves.load(3).data->shards == 5);
    saves.erase(1);
    CHECK(saves.load(1).status == SaveSystem::Status::Empty);
}

TEST_CASE("a corrupt slot falls back to the backup taken before the last save") {
    auto owned = std::make_unique<MemoryStorage>();
    MemoryStorage* mem = owned.get();
    SaveSystem saves(std::move(owned));
    SaveData first = sample();
    first.shards = 100;
    SaveData second = sample();
    second.shards = 200;
    REQUIRE(saves.save(2, first));
    REQUIRE(saves.save(2, second));  // first becomes slot_2.bak
    // Damage the live file.
    Bytes& live = mem->files()[SaveSystem::slotFile(2)];
    live[live.size() / 2] ^= 0xFF;
    SaveSystem::LoadResult r = saves.load(2);
    REQUIRE(r.data);
    CHECK(r.status == SaveSystem::Status::FromBackup);
    CHECK(r.data->shards == 100);
    CHECK(r.message.find("Slot 2 rusak") == 0);
    CHECK(r.message.find("Cadangan terakhir dari") != std::string::npos);
}

TEST_CASE("a corrupt slot with no readable backup says so") {
    auto owned = std::make_unique<MemoryStorage>();
    MemoryStorage* mem = owned.get();
    SaveSystem saves(std::move(owned));
    REQUIRE(saves.save(1, sample()));
    mem->files()[SaveSystem::slotFile(1)][30] ^= 0x01;
    SaveSystem::LoadResult r = saves.load(1);
    CHECK_FALSE(r.data);
    CHECK(r.status == SaveSystem::Status::Corrupt);
}

TEST_CASE("a damaged slot never overwrites the good backup") {
    auto owned = std::make_unique<MemoryStorage>();
    MemoryStorage* mem = owned.get();
    SaveSystem saves(std::move(owned));
    SaveData good = sample();
    good.shards = 7;
    REQUIRE(saves.save(1, good));
    REQUIRE(saves.save(1, good));
    mem->files()[SaveSystem::slotFile(1)][25] ^= 0x01;
    SaveData next = sample();
    next.shards = 8;
    REQUIRE(saves.save(1, next));  // the damaged file is not copied over the backup
    CHECK(SaveCodec::decode(mem->files()[SaveSystem::backupFile(1)]).data->shards == 7);
}
