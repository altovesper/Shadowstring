#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>

#include "data/SaveCodec.hpp"

namespace ss {

// Where bytes live (Strategy): plain files on the desktop, the IDBFS-backed
// folder in the browser, memory in tests.
class SaveStorage {
public:
    virtual ~SaveStorage() = default;
    virtual std::optional<Bytes> read(const std::string& name) const = 0;
    virtual bool write(const std::string& name, const Bytes& data) = 0;
    virtual void remove(const std::string& name) = 0;
    // Pushes writes to durable storage (IndexedDB on the web). No-op elsewhere.
    virtual void flush() {}
    // False while the web build is still pulling saves out of IndexedDB.
    virtual bool ready() const { return true; }
};

class MemoryStorage final : public SaveStorage {
public:
    std::optional<Bytes> read(const std::string& name) const override {
        auto it = files_.find(name);
        if (it == files_.end()) return std::nullopt;
        return it->second;
    }
    bool write(const std::string& name, const Bytes& data) override {
        files_[name] = data;
        return true;
    }
    void remove(const std::string& name) override { files_.erase(name); }
    std::map<std::string, Bytes>& files() { return files_; }

private:
    std::map<std::string, Bytes> files_;
};

class FileStorage : public SaveStorage {
public:
    explicit FileStorage(std::string dir);
    std::optional<Bytes> read(const std::string& name) const override;
    bool write(const std::string& name, const Bytes& data) override;
    void remove(const std::string& name) override;
    const std::string& dir() const { return dir_; }

private:
    std::string dir_;
};

// The browser: files under /saves, a folder mounted on IndexedDB through
// IDBFS. Writes land in memory first; flush() starts FS.syncfs.
class IdbfsStorage final : public FileStorage {
public:
    IdbfsStorage();
    void flush() override;
    bool ready() const override;
};

// The default storage for this platform.
std::unique_ptr<SaveStorage> makePlatformStorage();

// Three slots, each a versioned file with a CRC and a backup written before
// every save (docs/ERD.md 4.2). Loading never throws: a bad file falls back
// to the backup and says so.
class SaveSystem {
public:
    enum class Status : std::uint8_t { Empty, Ok, FromBackup, Corrupt };

    struct LoadResult {
        Status status = Status::Empty;
        std::optional<SaveData> data;
        std::string message;  // for the player, in Indonesian; empty when all is well
    };

    explicit SaveSystem(std::unique_ptr<SaveStorage> storage) : storage_(std::move(storage)) {}

    LoadResult load(int slot) const;
    bool save(int slot, const SaveData& data);
    void erase(int slot);
    bool ready() const { return storage_->ready(); }
    SaveStorage& storage() { return *storage_; }

    static std::string slotFile(int slot) { return "slot_" + std::to_string(slot) + ".sav"; }
    static std::string backupFile(int slot) { return "slot_" + std::to_string(slot) + ".bak"; }

private:
    std::unique_ptr<SaveStorage> storage_;
};

}  // namespace ss

namespace ss {

struct Settings;

// Settings live in their own small text file beside the slots, so a bad
// slot never resets them.
inline constexpr const char* kSettingsFile = "settings.cfg";
Bytes encodeSettings(const Settings& s);
void decodeSettings(const Bytes& data, Settings& s);

}  // namespace ss
