#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "data/SaveData.hpp"

namespace ss {

using Bytes = std::vector<std::uint8_t>;

std::uint32_t crc32(const std::uint8_t* data, std::size_t size);

// The slot file, little-endian:
//   "SSAV"  u16 format_version  u16 reserved  u32 payload_size
//   payload (fields of save_slots, then save_flags, then save_shades)
//   u32 CRC-32 of everything before it
// Older versions decode through the migrations in SaveMigrations.
class SaveCodec {
public:
    enum class Error : std::uint8_t { None, TooShort, BadMagic, BadChecksum, FutureVersion, Truncated };

    struct Result {
        std::optional<SaveData> data;
        Error error = Error::None;
        int versionRead = 0;  // the version in the file, before migration
    };

    static Bytes encode(const SaveData& data);
    static Result decode(const Bytes& bytes);
    static const char* describe(Error e);

    // The version 1 layout, kept so the migration can be tested against
    // real bytes (v1 had no Bayang block and no completion figure).
    static Bytes encodeV1(const SaveData& data);
};

// Pure, one step per version (docs/ERD.md 4.2).
SaveData migrateV1ToV2(SaveData v1);

}  // namespace ss
