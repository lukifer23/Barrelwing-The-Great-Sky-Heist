#pragma once

#include "campaign.hpp"

#include <array>
#include <atomic>
#include <condition_variable>
#include <filesystem>
#include <mutex>
#include <optional>
#include <thread>

namespace bw {

struct Profile {
    int bestScore = 0;
    bool bridgeUnlocked = false;
    int bridgeBest = 0;
    std::optional<Snapshot> run;
};

struct Save {
    std::uint64_t revision = 0;
    int selected = 0;
    std::array<Profile, 3> profiles;
};

class Journal {
public:
    explicit Journal(std::filesystem::path directory);
    ~Journal();
    Journal(const Journal&) = delete;
    Journal& operator=(const Journal&) = delete;

    Save save;
    void enqueue();
    bool failed() const { return writeFailed; }
    bool flush();

private:
    void writeLoop();

    std::filesystem::path directory;
    std::atomic_bool writeFailed = false;
    std::mutex mutex;
    std::condition_variable changed;
    std::optional<Save> pending;
    bool stopping = false, writing = false;
    int nextSlot = 0;
    std::uint64_t committed = 0;
    bool protectedSave = false;
    std::thread worker;
};

}
