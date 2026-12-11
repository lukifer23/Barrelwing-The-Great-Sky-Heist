#include "journal.hpp"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <utility>

#ifdef _WIN32
#include <io.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace bw {
namespace {

constexpr std::size_t maxBytes = 32 * 1024;

std::uint32_t digest(std::string_view bytes) {
    std::uint32_t hash = 2166136261u;
    for (unsigned char byte : bytes) hash = (hash ^ byte) * 16777619u;
    return hash;
}

std::string encode(const Save& save) {
    std::ostringstream data;
    data << save.revision << ' ' << save.selected << '\n';
    for (const auto& profile : save.profiles) {
        data << profile.bestScore << ' ' << profile.run.has_value() << ' ' << profile.bridgeUnlocked << ' ' << profile.bridgeBest << '\n';
        if (!profile.run) continue;
        const auto& r = *profile.run;
        data << r.stageId << ' ' << r.checkpoint << ' ' << r.lives << ' ' << r.hearts << ' ' << r.coins << ' '
             << r.score << ' ' << r.deaths << ' ' << r.ticks << '\n';
        for (const auto* ids : {&r.collected, &r.defeated}) {
            data << ids->size();
            for (auto id : *ids) data << ' ' << id;
            data << '\n';
        }
    }
    const std::string contents = data.str();
    return "BWN2 " + std::to_string(digest(contents)) + '\n' + contents;
}

std::optional<Save> read(const std::filesystem::path& path) {
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    if (error || size > maxBytes) return std::nullopt;
    std::ifstream file(path, std::ios::binary);
    std::string magic;
    std::uint32_t expected;
    if (!(file >> magic >> expected) || (magic != "BWN1" && magic != "BWN2") || file.get() != '\n') return std::nullopt;
    const bool legacy = magic == "BWN1";
    const std::string contents((std::istreambuf_iterator<char>(file)), {});
    if (digest(contents) != expected) return std::nullopt;
    std::istringstream data(contents);
    Save save;
    if (!(data >> save.revision >> save.selected) || save.selected < 0 || save.selected >= 3) return std::nullopt;
    for (auto& profile : save.profiles) {
        bool hasRun = false;
        if (!(data >> profile.bestScore >> hasRun) || profile.bestScore < 0) return std::nullopt;
        if (!legacy && (!(data >> profile.bridgeUnlocked >> profile.bridgeBest) || profile.bridgeBest < 0)) return std::nullopt;
        if (legacy) profile.bridgeUnlocked = profile.bestScore > 0;
        if (!hasRun) continue;
        auto& r = profile.run.emplace();
        if (!legacy && (!(data >> r.stageId) || (r.stageId != 1 && r.stageId != 2))) return std::nullopt;
        if (!(data >> r.checkpoint >> r.lives >> r.hearts >> r.coins >> r.score >> r.deaths >> r.ticks)
            || r.lives < 1 || r.hearts < 1 || r.hearts > 3 || r.coins < 0 || r.score < 0 || r.deaths < 0) return std::nullopt;
        for (auto* ids : {&r.collected, &r.defeated}) {
            unsigned count;
            if (!(data >> count) || count > 512) return std::nullopt;
            ids->resize(count);
            for (auto& id : *ids) if (!(data >> id)) return std::nullopt;
        }
    }
    return save;
}

std::filesystem::path slotPath(const std::filesystem::path& directory, int slot) {
    return directory / ("delivery-" + std::to_string(slot) + ".save");
}

bool write(const std::filesystem::path& directory, int slot, const Save& save) {
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    if (error) return false;
    const auto target = slotPath(directory, slot);
    auto staging = target;
    staging += ".tmp";
    const auto bytes = encode(save);
#ifdef _WIN32
    FILE* file = nullptr;
    if (_wfopen_s(&file, staging.c_str(), L"wb") != 0) return false;
#else
    auto* file = std::fopen(staging.c_str(), "wb");
#endif
    if (!file) return false;
    bool ok = std::fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size() && std::fflush(file) == 0;
#ifdef _WIN32
    if (ok) ok = _commit(_fileno(file)) == 0;
#else
    if (ok) ok = fsync(fileno(file)) == 0;
#endif
    if (std::fclose(file) || !ok) return false;
#ifdef _WIN32
    std::filesystem::remove(target, error);
    if (error) return false;
#endif
    std::filesystem::rename(staging, target, error);
    if (error) return false;
#ifndef _WIN32
    const int fd = open(directory.c_str(), O_RDONLY | O_DIRECTORY);
    if (fd < 0) return false;
    const bool synced = fsync(fd) == 0;
    close(fd);
    return synced;
#else
    return true;
#endif
}

}

Journal::Journal(std::filesystem::path path) : directory(std::move(path)) {
    for (int i = 0; i < 2; ++i) {
        if (auto value = read(slotPath(directory, i)); value && value->revision > save.revision) {
            save = std::move(*value);
            nextSlot = 1 - i;
        }
    }
    worker = std::thread(&Journal::writeLoop, this);
}

Journal::~Journal() {
    {
        std::lock_guard lock(mutex);
        stopping = true;
    }
    changed.notify_all();
    worker.join();
}

void Journal::enqueue() {
    {
        std::lock_guard lock(mutex);
        ++save.revision;
        pending = save;
    }
    changed.notify_one();
}

void Journal::flush() {
    std::unique_lock lock(mutex);
    changed.wait(lock, [&] { return !pending && !writing; });
}

void Journal::writeLoop() {
    for (;;) {
        std::unique_lock lock(mutex);
        changed.wait(lock, [&] { return stopping || pending.has_value(); });
        if (!pending) return;
        auto snapshot = std::move(*pending);
        pending.reset();
        writing = true;
        lock.unlock();
        const bool succeeded = write(directory, nextSlot, snapshot);
        if (succeeded) nextSlot = 1 - nextSlot;
        writeFailed = !succeeded;
        lock.lock();
        writing = false;
        changed.notify_all();
    }
}

}
