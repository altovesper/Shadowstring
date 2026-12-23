#include "data/SaveCodec.hpp"

#include <array>
#include <cstring>

namespace ss {
namespace {

constexpr std::array<std::uint8_t, 4> kMagic{'S', 'S', 'A', 'V'};
constexpr std::size_t kHeader = 12;

std::array<std::uint32_t, 256> makeTable() {
    std::array<std::uint32_t, 256> t{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (int k = 0; k < 8; ++k) c = (c & 1u) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        t[i] = c;
    }
    return t;
}

class Writer {
public:
    void u8(std::uint8_t v) { out.push_back(v); }
    void u16(std::uint16_t v) {
        u8(static_cast<std::uint8_t>(v));
        u8(static_cast<std::uint8_t>(v >> 8));
    }
    void u32(std::uint32_t v) {
        for (int i = 0; i < 4; ++i) u8(static_cast<std::uint8_t>(v >> (8 * i)));
    }
    void i32(std::int32_t v) { u32(static_cast<std::uint32_t>(v)); }
    void i64(std::int64_t v) {
        auto u = static_cast<std::uint64_t>(v);
        for (int i = 0; i < 8; ++i) u8(static_cast<std::uint8_t>(u >> (8 * i)));
    }
    void f32(float v) {
        std::uint32_t u = 0;
        std::memcpy(&u, &v, 4);
        u32(u);
    }
    void str(const std::string& s) {
        u16(static_cast<std::uint16_t>(s.size()));
        out.insert(out.end(), s.begin(), s.end());
    }
    Bytes out;
};

class Reader {
public:
    Reader(const std::uint8_t* p, std::size_t n) : p_(p), n_(n) {}
    bool ok() const { return ok_; }
    std::uint8_t u8() {
        if (i_ + 1 > n_) {
            ok_ = false;
            return 0;
        }
        return p_[i_++];
    }
    std::uint16_t u16() {
        std::uint16_t lo = u8();
        std::uint16_t hi = u8();
        return static_cast<std::uint16_t>(lo | (hi << 8));
    }
    std::uint32_t u32() {
        std::uint32_t v = 0;
        for (int i = 0; i < 4; ++i) v |= static_cast<std::uint32_t>(u8()) << (8 * i);
        return v;
    }
    std::int32_t i32() { return static_cast<std::int32_t>(u32()); }
    std::int64_t i64() {
        std::uint64_t v = 0;
        for (int i = 0; i < 8; ++i) v |= static_cast<std::uint64_t>(u8()) << (8 * i);
        return static_cast<std::int64_t>(v);
    }
    float f32() {
        std::uint32_t u = u32();
        float f = 0.0f;
        std::memcpy(&f, &u, 4);
        return f;
    }
    std::string str() {
        std::size_t len = u16();
        if (i_ + len > n_) {
            ok_ = false;
            return {};
        }
        std::string s(reinterpret_cast<const char*>(p_ + i_), len);
        i_ += len;
        return s;
    }

private:
    const std::uint8_t* p_;
    std::size_t n_;
    std::size_t i_ = 0;
    bool ok_ = true;
};

// Fields shared by every version, in file order.
void writeCore(Writer& w, const SaveData& d) {
    w.i64(d.savedAt);
    w.i32(d.playTimeMs);
    w.str(d.lastCampfireId);
    w.u8(static_cast<std::uint8_t>(d.hpMax));
    w.u8(static_cast<std::uint8_t>(d.hp));
    w.u8(static_cast<std::uint8_t>(d.emberMax));
    w.u8(static_cast<std::uint8_t>(d.ember));
    w.i32(d.shards);
    w.u8(static_cast<std::uint8_t>(d.charmSlots));
    w.i32(d.deaths);
}

void readCore(Reader& r, SaveData& d) {
    d.savedAt = r.i64();
    d.playTimeMs = r.i32();
    d.lastCampfireId = r.str();
    d.hpMax = r.u8();
    d.hp = r.u8();
    d.emberMax = r.u8();
    d.ember = r.u8();
    d.shards = r.i32();
    d.charmSlots = r.u8();
    d.deaths = r.i32();
}

void writeFlags(Writer& w, const SaveData& d) {
    w.u16(static_cast<std::uint16_t>(d.flags.size()));
    for (const SaveFlag& f : d.flags) {
        w.u8(static_cast<std::uint8_t>(f.kind));
        w.str(f.contentId);
        w.i32(f.setAtMs);
    }
}

bool readFlags(Reader& r, SaveData& d) {
    std::size_t n = r.u16();
    d.flags.clear();
    for (std::size_t i = 0; i < n && r.ok(); ++i) {
        SaveFlag f;
        std::uint8_t kind = r.u8();
        f.contentId = r.str();
        f.setAtMs = r.i32();
        // Unknown kinds from a newer build are dropped, not fatal.
        if (kind < static_cast<std::uint8_t>(FlagKind::Count)) {
            f.kind = static_cast<FlagKind>(kind);
            d.flags.push_back(std::move(f));
        }
    }
    return r.ok();
}

Bytes frame(std::uint16_t version, const Bytes& payload) {
    Writer w;
    for (std::uint8_t b : kMagic) w.u8(b);
    w.u16(version);
    w.u16(0);
    w.u32(static_cast<std::uint32_t>(payload.size()));
    w.out.insert(w.out.end(), payload.begin(), payload.end());
    w.u32(crc32(w.out.data(), w.out.size()));
    return std::move(w.out);
}

}  // namespace

std::uint32_t crc32(const std::uint8_t* data, std::size_t size) {
    static const std::array<std::uint32_t, 256> table = makeTable();
    std::uint32_t c = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < size; ++i) c = table[(c ^ data[i]) & 0xFFu] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

Bytes SaveCodec::encode(const SaveData& d) {
    Writer w;
    writeCore(w, d);
    w.u8(static_cast<std::uint8_t>(d.completionPct));
    writeFlags(w, d);
    w.u8(d.shade ? 1 : 0);
    if (d.shade) {
        w.str(d.shade->roomId);
        w.f32(d.shade->x);
        w.f32(d.shade->y);
        w.i32(d.shade->shards);
    }
    return frame(static_cast<std::uint16_t>(kSaveFormatVersion), w.out);
}

Bytes SaveCodec::encodeV1(const SaveData& d) {
    Writer w;
    writeCore(w, d);
    writeFlags(w, d);
    return frame(1, w.out);
}

SaveCodec::Result SaveCodec::decode(const Bytes& bytes) {
    Result res;
    if (bytes.size() < kHeader + 4) {
        res.error = Error::TooShort;
        return res;
    }
    if (std::memcmp(bytes.data(), kMagic.data(), 4) != 0) {
        res.error = Error::BadMagic;
        return res;
    }
    std::size_t body = bytes.size() - 4;
    std::uint32_t stored = static_cast<std::uint32_t>(bytes[body]) | (static_cast<std::uint32_t>(bytes[body + 1]) << 8) |
                           (static_cast<std::uint32_t>(bytes[body + 2]) << 16) | (static_cast<std::uint32_t>(bytes[body + 3]) << 24);
    if (crc32(bytes.data(), body) != stored) {
        res.error = Error::BadChecksum;
        return res;
    }
    Reader head(bytes.data() + 4, kHeader - 4);
    int version = head.u16();
    head.u16();
    std::size_t payload = head.u32();
    res.versionRead = version;
    if (version > kSaveFormatVersion) {
        res.error = Error::FutureVersion;
        return res;
    }
    if (kHeader + payload != body) {
        res.error = Error::Truncated;
        return res;
    }
    Reader r(bytes.data() + kHeader, payload);
    SaveData d;
    readCore(r, d);
    if (version >= 2) d.completionPct = r.u8();
    readFlags(r, d);
    if (version >= 2 && r.u8() == 1) {
        SaveShade s;
        s.roomId = r.str();
        s.x = r.f32();
        s.y = r.f32();
        s.shards = r.i32();
        d.shade = s;
    }
    if (!r.ok()) {
        res.error = Error::Truncated;
        return res;
    }
    d.formatVersion = version;
    if (version == 1) d = migrateV1ToV2(std::move(d));
    res.data = std::move(d);
    return res;
}

const char* SaveCodec::describe(Error e) {
    switch (e) {
        case Error::None: return "ok";
        case Error::TooShort: return "file is too short";
        case Error::BadMagic: return "not a Shadowstring save";
        case Error::BadChecksum: return "checksum does not match";
        case Error::FutureVersion: return "made by a newer build";
        case Error::Truncated: return "file is cut short";
    }
    return "unknown";
}

SaveData migrateV1ToV2(SaveData d) {
    // v2 added the Bayang block (none in a v1 file) and a stored completion
    // figure, derived here from what the flags already record.
    d.shade.reset();
    int done = d.count(FlagKind::BossDefeated) * 20 + d.count(FlagKind::Ability) * 10 + d.count(FlagKind::RoomVisited);
    d.completionPct = std::min(100, done);
    d.formatVersion = 2;
    return d;
}

}  // namespace ss
