#include "journal.hpp"

#include "acorn_trail.hpp"
#include <algorithm>
#include <set>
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
    data << save.revision << ' ' << save.selected << ' ' << save.swapAttack << ' ' << save.showFps << '\n';
    for (const auto& profile : save.profiles) {
        data << profile.bestScore << ' ' << profile.run.has_value() << ' ' << profile.bridgeUnlocked << ' ' << profile.bridgeBest << '\n';
        data << profile.records.size();
        for(const auto& [id,score]:profile.records) data << ' ' << id << ' ' << score;
        data << '\n';
        data << profile.sprintBest[0] << ' ' << profile.sprintBest[1] << ' ' << profile.family.size();
        for(auto [key,score]:profile.family) data << ' ' << key << ' ' << score;
        data << '\n';
        const auto& s=profile.setup;
        data << s.player << ' ' << s.cpu << ' ' << s.arena << ' ' << s.difficulty << ' ' << s.race << ' '
             << profile.wins << ' ' << profile.losses << ' ' << profile.kos << ' ' << profile.streak << ' ' << profile.bestStreak << '\n';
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
    return "BWN5 " + std::to_string(digest(contents)) + '\n' + contents;
}

std::optional<Save> read(const std::filesystem::path& path) {
    std::error_code error;
    const auto size = std::filesystem::file_size(path, error);
    if (error || size > maxBytes) return std::nullopt;
    std::ifstream file(path, std::ios::binary);
    std::string magic;
    std::uint32_t expected;
    if (!(file >> magic >> expected) || (magic != "BWN1" && magic != "BWN2" && magic != "BWN3" && magic != "BWN4" && magic != "BWN5") || file.get() != '\n') return std::nullopt;
    const bool legacy = magic == "BWN1";
    const std::string contents((std::istreambuf_iterator<char>(file)), {});
    if (digest(contents) != expected) return std::nullopt;
    std::istringstream data(contents);
    if (contents.find('-') != std::string::npos) return std::nullopt;
    Save save;
    if (!(data >> save.revision >> save.selected) || save.revision == 0 || save.revision == UINT64_MAX || save.selected < 0 || save.selected >= 3) return std::nullopt;
    const bool brawl=magic=="BWN5";
    const bool sprint=brawl || magic=="BWN4";
    const bool drift=sprint || magic=="BWN3";
    if(brawl && !(data>>save.swapAttack>>save.showFps)) return std::nullopt;
    for (auto& profile : save.profiles) {
        bool hasRun = false;
        if (!(data >> profile.bestScore >> hasRun) || profile.bestScore < 0 || profile.bestScore > 1000000000) return std::nullopt;
        if (!legacy && (!(data >> profile.bridgeUnlocked >> profile.bridgeBest) || profile.bridgeBest < 0 || profile.bridgeBest > 1000000000)) return std::nullopt;
        if (legacy) profile.bridgeUnlocked = profile.bestScore > 0;
        if(drift) {
            unsigned n;
            if(!(data>>n) || n>std::size(content::stages)) return std::nullopt;
            for(unsigned i=0;i<n;++i) {
                int id,score;
                if(!(data>>id>>score) || score<=0 || score>1000000000 || id==1 || id==2 ||
                   std::ranges::find(content::stages,id,&StageData::id)==std::end(content::stages) ||
                   !profile.records.emplace(id,score).second) return std::nullopt;
            }
        }
        if(sprint) {
            for(auto& best:profile.sprintBest)
                if(!(data>>best) || best<0 || best>1000000000) return std::nullopt;
            unsigned count;
            if(!(data>>count) || count>12) return std::nullopt;
            for(unsigned i=0;i<count;++i) {
                unsigned key; int score;
                if(!(data>>key>>score) || key>=(1u<<21) || score<=0 || score>1000000000 ||
                   profile.courseBest(key)) return std::nullopt;
                profile.recordCourse(key,score);
            }
        }
        if(brawl) {
            auto& s=profile.setup;
            if(!(data>>s.player>>s.cpu>>s.arena>>s.difficulty>>s.race) || !s.valid()) return std::nullopt;
            for(auto value:{&profile.wins,&profile.losses,&profile.kos,&profile.streak,&profile.bestStreak})
                if(!(data>>*value) || *value<0 || *value>1000000000) return std::nullopt;
            if(profile.streak>profile.bestStreak || profile.bestStreak>profile.wins) return std::nullopt;
        }
        if (!hasRun) continue;
        auto& r = profile.run.emplace();
        if (!legacy && !(data >> r.stageId)) return std::nullopt;
        const auto stage = std::ranges::find(content::stages, r.stageId, &StageData::id);
        if (stage == std::end(content::stages)) return std::nullopt;
        if(r.stageId==3 && (!drift || !profile.bridgeBest)) return std::nullopt;
        const auto objects = stage->objects;
        if (!(data >> r.checkpoint >> r.lives >> r.hearts >> r.coins >> r.score >> r.deaths >> r.ticks)
            || r.lives > 1000 || r.coins > 1000000 || r.score > 1000000000 || r.deaths > 1000000 || r.ticks > 2000000000 || r.lives < 1 || r.hearts < 1 || r.hearts > 3 || r.coins < 0 || r.score < 0 || r.deaths < 0) return std::nullopt;
        if (r.checkpoint && !std::ranges::any_of(objects, [&](auto& o) {
            return o.kind == ObjectKind::checkpoint && o.id == r.checkpoint;
        })) return std::nullopt;
        std::set<std::uint32_t> seen;
        for (auto* ids : {&r.collected, &r.defeated}) {
            unsigned count;
            if (!(data >> count) || count > objects.size()) return std::nullopt;
            ids->resize(count);
            for (auto& id : *ids) {
                if (!(data >> id) || !seen.insert(id).second) return std::nullopt;
                const auto obj = std::ranges::find(objects, id, &Object::id);
                if (obj == objects.end()) return std::nullopt;
                const auto kind = obj->kind;
                if (ids == &r.defeated ? kind != ObjectKind::enemy :
                    kind != ObjectKind::coin && kind != ObjectKind::gem && kind != ObjectKind::windCrystal && kind != ObjectKind::powerup)
                    return std::nullopt;
            }
        }
    }
    data >> std::ws;
    if (!data.eof()) return std::nullopt;
    return save;
}

std::filesystem::path slotPath(const std::filesystem::path& directory, int slot) {
    return directory / ("delivery-" + std::to_string(slot) + ".save");
}

// A missing slot is writable. Reject links, unreadable records and unknown
// format versions even when they arrived after this session was opened.
bool protectedSlot(const std::filesystem::path& path) {
    std::error_code ec;
    const auto status = std::filesystem::symlink_status(path, ec);
    if (status.type() == std::filesystem::file_type::not_found) return false;
    if (ec || !std::filesystem::is_regular_file(status)) return true;
    std::ifstream file(path, std::ios::binary);
    if (!file) return true;
    std::string header;
    file.width(16);
    file >> header;
    return file.bad() || (header.starts_with("BWN") && header != "BWN1" && header != "BWN2" && header != "BWN3" && header != "BWN4" && header != "BWN5");
}

bool write(const std::filesystem::path& directory, int slot, const Save& save) {
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    if (error) return false;
    if (protectedSlot(slotPath(directory, 0)) || protectedSlot(slotPath(directory, 1))) return false;
    const auto target = slotPath(directory, slot);
    auto staging = target;
    staging += "." + std::to_string(save.revision) + ".tmp";
    while (std::filesystem::exists(std::filesystem::symlink_status(staging, error))) {
        staging += ".new";
        if (staging.filename().native().size() > 220) return false;
    }
    if (std::filesystem::is_regular_file(target, error) && !read(target)) {
        auto backup = target;
        backup += ".damaged." + std::to_string(save.revision);
        while (std::filesystem::exists(std::filesystem::symlink_status(backup, error))) {
            backup += ".new";
            if (backup.filename().native().size() > 220) return false;
        }
        if (!std::filesystem::copy_file(target, backup, error)) return false;
    }
    const auto bytes = encode(save);
#ifdef _WIN32
    FILE* file = nullptr;
    if (_wfopen_s(&file, staging.c_str(), L"wbx") != 0) return false;
#else
    auto* file = std::fopen(staging.c_str(), "wbx");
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
        const auto path = slotPath(directory, i);
        if (protectedSlot(path)) { protectedSave = true; continue; }
        if (auto value = read(path); value && value->revision > save.revision) {
            save = std::move(*value);
            nextSlot = 1 - i;
        }
    }
    committed = save.revision;
    writeFailed = protectedSave;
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
        pendingWrite = true;
    }
    changed.notify_one();
}

bool Journal::flush() {
    std::unique_lock lock(mutex);
    changed.wait(lock, [&] { return !pending && !writing; });
    return !protectedSave && committed == save.revision;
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
        const bool succeeded = !protectedSave && write(directory, nextSlot, snapshot);
        if (succeeded) nextSlot = 1 - nextSlot;
        writeFailed = !succeeded;
        lock.lock();
        if (succeeded) committed = snapshot.revision;
        writing = false;
        pendingWrite = pending.has_value();
        changed.notify_all();
    }
}

}
