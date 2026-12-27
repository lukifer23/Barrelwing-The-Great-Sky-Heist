#pragma once

#include "campaign.hpp"
#include "brawl.hpp"

#include <array>
#include <atomic>
#include <condition_variable>
#include <filesystem>
#include <mutex>
#include <map>
#include <optional>
#include <thread>

namespace bw {

struct Stamps {
    std::uint32_t time = 0;
    unsigned gems = 0;
    bool clean = false, express = false;
};

struct Profile {
    BrawlSetup setup;
    int wins=0, losses=0, kos=0, streak=0, bestStreak=0;
    int bestScore = 0;
    bool bridgeUnlocked = false;
    int bridgeBest = 0;
    std::optional<Snapshot> run;
    std::map<int,int> records;
    std::map<int,Stamps> stamps;
    std::array<int,2> sprintBest{};
    // FIFO by first completion, not by last improvement.
    std::vector<std::pair<unsigned,int>> family;
    int courseBest(unsigned key) const {
        for(auto [k,value]:family) if(k==key) return value;
        return 0;
    }
    void recordCourse(unsigned key,int score) {
        for(auto& [k,value]:family) if(k==key) {
            if(score>value) value=score;
            return;
        }
        if(family.size()==12) family.erase(family.begin());
        family.emplace_back(key,score);
    }
    int best(int id) const {
        if(id==1) return bestScore;
        if(id==2) return bridgeBest;
        const auto found=records.find(id);
        return found==records.end()?0:found->second;
    }
    Stamps awards(int id) const {
        const auto found = stamps.find(id);
        return found == stamps.end() ? Stamps{} : found->second;
    }
    int cleared() const;
    int gemTotal() const;
    bool goldStamp(int chapter) const;
    void finish(const Campaign& delivery);
    void complete(int id,int score) {
        if(id==1) bridgeUnlocked=true;
        auto& value=id==1 ? bestScore : id==2 ? bridgeBest : records[id];
        if(score>value) value=score;
    }
};

struct Save {
    std::uint64_t revision = 0;
    int selected = 0;
    bool swapAttack=false, showFps=false;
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
    bool saving() const { return pendingWrite; }
    bool failed() const { return writeFailed; }
    bool newerSave() const { return conflict; }
    bool flush();

private:
    void writeLoop();

    std::filesystem::path directory;
    std::atomic_bool pendingWrite = false;
    std::atomic_bool writeFailed = false, conflict = false;
    std::mutex mutex;
    std::condition_variable changed;
    std::optional<Save> pending;
    bool stopping = false, writing = false;
    int nextSlot = 0;
    std::uint64_t committed = 0;
    std::thread worker;
};

}
