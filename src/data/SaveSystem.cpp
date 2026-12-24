#include "data/SaveSystem.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>

#if defined(__EMSCRIPTEN__)
#include <emscripten/emscripten.h>
#pragma clang diagnostic ignored "-Wdollar-in-identifier-extension"
#endif

namespace ss {
namespace {

// "07.15" local time, for the message about a restored backup.
std::string clockOf(std::int64_t unixSeconds) {
    std::time_t t = static_cast<std::time_t>(unixSeconds);
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &t);
#else
    localtime_r(&t, &local);
#endif
    char buf[8];
    std::snprintf(buf, sizeof buf, "%02d.%02d", local.tm_hour, local.tm_min);
    return buf;
}

}  // namespace

FileStorage::FileStorage(std::string dir) : dir_(std::move(dir)) {
    std::error_code ec;
    std::filesystem::create_directories(dir_, ec);
}

std::optional<Bytes> FileStorage::read(const std::string& name) const {
    std::ifstream in(dir_ + "/" + name, std::ios::binary);
    if (!in) return std::nullopt;
    Bytes data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return data;
}

bool FileStorage::write(const std::string& name, const Bytes& data) {
    // Write beside, then rename, so a crash mid-write never leaves half a file.
    std::string path = dir_ + "/" + name;
    std::string tmp = path + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
        if (!out) return false;
    }
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        std::filesystem::remove(path, ec);
        std::filesystem::rename(tmp, path, ec);
    }
    return !ec;
}

void FileStorage::remove(const std::string& name) {
    std::error_code ec;
    std::filesystem::remove(dir_ + "/" + name, ec);
}

IdbfsStorage::IdbfsStorage() : FileStorage("/saves") {}

void IdbfsStorage::flush() {
#if defined(__EMSCRIPTEN__)
    // Persist the in-memory /saves folder to IndexedDB. Errors stay quiet
    // in the console; the game keeps its copy in memory either way.
    EM_ASM({
        if (typeof FS === 'undefined' || !Module.ssSavesMounted) return;
        FS.syncfs(false, function (err) { Module.ssLastSync = err ? 'error' : 'ok'; });
    });
#endif
}

bool IdbfsStorage::ready() const {
#if defined(__EMSCRIPTEN__)
    return EM_ASM_INT({ return Module.ssSavesReady ? 1 : 0; }) != 0;
#else
    return true;
#endif
}

std::unique_ptr<SaveStorage> makePlatformStorage() {
#if defined(__EMSCRIPTEN__)
    return std::make_unique<IdbfsStorage>();
#else
    std::string base;
    if (const char* appdata = std::getenv("APPDATA")) base = std::string(appdata) + "/Shadowstring";
    else if (const char* home = std::getenv("HOME")) base = std::string(home) + "/.local/share/shadowstring";
    else base = "saves";
    return std::make_unique<FileStorage>(base);
#endif
}

SaveSystem::LoadResult SaveSystem::load(int slot) const {
    LoadResult res;
    std::optional<Bytes> main = storage_->read(slotFile(slot));
    if (!main) return res;  // Empty
    SaveCodec::Result r = SaveCodec::decode(*main);
    if (r.data) {
        res.status = Status::Ok;
        res.data = std::move(r.data);
        return res;
    }
    // The slot is damaged: fall back to the copy taken before the last save.
    if (std::optional<Bytes> bak = storage_->read(backupFile(slot))) {
        SaveCodec::Result b = SaveCodec::decode(*bak);
        if (b.data) {
            res.status = Status::FromBackup;
            res.message = "Slot " + std::to_string(slot) + " rusak. Cadangan terakhir dari " + clockOf(b.data->savedAt) + " dipakai.";
            res.data = std::move(b.data);
            return res;
        }
    }
    res.status = Status::Corrupt;
    res.message = "Slot " + std::to_string(slot) + " rusak dan tidak ada cadangan yang bisa dibaca.";
    return res;
}

bool SaveSystem::save(int slot, const SaveData& data) {
    // Keep the last good file as the backup before replacing it.
    if (std::optional<Bytes> current = storage_->read(slotFile(slot))) {
        if (SaveCodec::decode(*current).data) storage_->write(backupFile(slot), *current);
    }
    bool ok = storage_->write(slotFile(slot), SaveCodec::encode(data));
    storage_->flush();
    return ok;
}

void SaveSystem::erase(int slot) {
    storage_->remove(slotFile(slot));
    storage_->remove(backupFile(slot));
    storage_->flush();
}

}  // namespace ss

#include <sstream>

#include "core/Settings.hpp"

namespace ss {

Bytes encodeSettings(const Settings& s) {
    std::ostringstream out;
    out << "reduced_motion=" << (s.reducedMotion ? 1 : 0) << "\n";
    out << "shake=" << static_cast<int>(s.shakeScale * 100.0f + 0.5f) << "\n";
    out << "master=" << static_cast<int>(s.masterVolume * 100.0f + 0.5f) << "\n";
    out << "music=" << static_cast<int>(s.musicVolume * 100.0f + 0.5f) << "\n";
    out << "sfx=" << static_cast<int>(s.sfxVolume * 100.0f + 0.5f) << "\n";
    std::string text = out.str();
    return Bytes(text.begin(), text.end());
}

void decodeSettings(const Bytes& data, Settings& s) {
    std::istringstream in(std::string(data.begin(), data.end()));
    std::string line;
    while (std::getline(in, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        int value = std::atoi(line.c_str() + eq + 1);
        if (key == "reduced_motion") s.reducedMotion = value != 0;
        if (key == "shake") s.shakeScale = static_cast<float>(std::clamp(value, 0, 100)) / 100.0f;
        float level = static_cast<float>(std::clamp(value, 0, 100)) / 100.0f;
        // "volume" is the single level written before the mixer had three.
        if (key == "volume" || key == "master") s.masterVolume = level;
        if (key == "music") s.musicVolume = level;
        if (key == "sfx") s.sfxVolume = level;
    }
}

}  // namespace ss
