#include "isolated.hpp"
#include "acorn_trail.hpp"
#include "journal.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {
using namespace bw;

void expect(bool condition, const char* reason) {
    if (!condition) throw std::runtime_error(reason);
}

struct Pilot {
    int heldFrames = 0;
    int lastJump = -100;
    int lastDash = -100;
    float previousX = 0;
    bool addedFlap = false;

    Input next(const Campaign& game, int frame, bool stopAtFlag = false) {
        const auto& p = game.courier;
        const auto& target = *std::find_if(game.entities.begin(), game.entities.end(), [&](const Entity& e) {
            return e.object.kind == (stopAtFlag ? ObjectKind::checkpoint : ObjectKind::exit);
        });
        const float difference = target.x - p.x;
        const float direction = difference < 0 ? -1 : 1;
        const bool nearTarget = std::abs(difference) < 46;
        const auto support = [&](float x) {
            return std::any_of(game.stage.terrain.begin(), game.stage.terrain.end(), [&](const Terrain& t) {
                return !t.decorative && x >= t.x && x < t.x + t.w && std::abs(p.y - t.y) < 4;
            });
        };
        const auto step = std::any_of(game.stage.terrain.begin(), game.stage.terrain.end(), [&](const Terrain& t) {
            return !t.decorative && !t.plank && t.x >= p.x && t.x < p.x + 30 && p.y > t.y && p.y - 24 < t.y + t.h;
        });
        const bool gap = p.grounded && support(p.x) && !support(p.x + 30 * direction);
        const bool stuck = p.grounded && std::abs(p.x - previousX) < 0.3f;
        const bool enemy = std::any_of(game.entities.begin(), game.entities.end(), [&](const Entity& entity) {
            return !entity.removed && entity.object.kind == ObjectKind::enemy && std::abs(entity.y - p.y) < 24
                && entity.x > p.x && entity.x < p.x + 60;
        });
        const bool safeLanding = std::any_of(game.stage.terrain.begin(), game.stage.terrain.end(), [&](const Terrain& t) {
            const float x = p.x + 50 * direction;
            return !t.decorative && x >= t.x && x < t.x + t.w && p.y <= t.y + 4 && t.y - p.y < 150;
        });
        const bool jump = !nearTarget && frame - lastJump > 19 && (p.grounded ? gap || step || stuck :
            p.vy > 45 && p.flaps > 0 && (!addedFlap || !safeLanding));
        const bool dash = !nearTarget && frame - lastDash > 60 && game.dashReady() && (enemy || (!p.grounded && p.vy > -80 && !safeLanding));
        if (jump) {
            lastJump = frame; heldFrames = 18;
            if (!p.grounded) addedFlap = true;
        }
        if (dash) lastDash = frame;
        previousX = p.x;
        return {std::abs(difference) > 6 ? direction : 0, jump, heldFrames-- > 0, dash};
    }
};

void report(std::string_view label, const Campaign& game) {
    const auto& r = game.progress;
    std::cout << label << " tick " << r.ticks << ", x " << game.courier.x << ", y " << game.courier.y
              << ", coins " << r.coins << ", lives " << r.lives << ", score " << r.score << '\n';
}

void clearBridge() {
    Campaign bridge(Snapshot{.stageId = 2});
    std::vector<const Object*> ladders;
    for (const auto& object : bridge.stage.objects) if (object.kind == ObjectKind::ladder) ladders.push_back(&object);
    const auto goal = std::find_if(bridge.stage.objects.begin(), bridge.stage.objects.end(), [](const auto& o) { return o.kind == ObjectKind::exit; });
    int current = 0, climbed = 0, lastJump = -100, lives = bridge.progress.lives;
    std::size_t peakBarrels = 0;
    for (int frame = 0; frame < 6800 && bridge.status == Campaign::Status::playing; ++frame) {
        const auto& p = bridge.courier;
        if (current < int(ladders.size()) && !bridge.isClimbing() && p.y <= ladders[current]->y + 2) {
            ++current;
            if (current > climbed) { climbed = current; report("Climbed a new ladder", bridge); }
        }
        if (current > 0 && p.y > ladders[current - 1]->y + 50) --current;
        const auto* target = current < int(ladders.size()) ? ladders[current] : &*goal;
        const float dx = target->x - p.x;
        const float direction = std::copysign(1.0f, dx);
        const bool close = std::abs(dx) < 10;
        const bool onLadder = bridge.isClimbing();
        const float edge = p.x + direction * 27;
        const bool groundAhead = std::any_of(bridge.stage.terrain.begin(), bridge.stage.terrain.end(), [&](const Terrain& terrain) {
            return edge >= terrain.x && edge < terrain.x + terrain.w && p.y - 5 < terrain.y && terrain.y < p.y + 35;
        });
        const bool jump = frame - lastJump > 21 && !onLadder && current < int(ladders.size()) &&
            (p.grounded ? (!groundAhead && !close) || p.y > target->y + target->parameter + 5 : p.vy > 55 && p.flaps > 0 && !close && p.y > target->y + 39);
        if (jump) lastJump = frame;
        const bool incoming = std::any_of(bridge.barrels.begin(), bridge.barrels.end(), [&](const auto& barrel) {
            return std::abs(barrel.y - (p.y - 11)) < 13 && std::abs(barrel.x - p.x) < 38;
        });
        const bool dash = !jump && !onLadder && !close && bridge.dashReady() && (incoming || (!p.grounded && p.vy > -10 && !groundAhead));
        if (lives != bridge.progress.lives) { lives = bridge.progress.lives; report("Barrel Bridge lost a life", bridge); }
        bridge.step({close || onLadder ? 0 : direction, jump, frame - lastJump < 19, dash,
            (close || onLadder) && current < int(ladders.size()) ? -1.0f : 0.0f});
        peakBarrels = std::max(peakBarrels, bridge.barrels.size());
    }
    std::cout << "Barrel Bridge climbed " << climbed << " of " << ladders.size() << " ladders, peak barrels " << peakBarrels
              << ", x " << bridge.courier.x << ", y " << bridge.courier.y << ", lives " << bridge.progress.lives << '\n';
    expect(bridge.status == Campaign::Status::cleared && climbed == int(ladders.size()) && peakBarrels > 0, "Barrel Bridge ordinary-input route did not clear");
}

}

int main(int argc, char** argv) {
    try {
        expect(argc == 2, "verification requires an isolated save directory");
        const auto directory = newVerificationDirectory(argv[1]);
        {
            const auto future = directory / "future";
            std::filesystem::create_directory(future);
            std::ofstream(future / "delivery-0.save") << "BWN3 123";
            Journal protectedJournal(future);
            protectedJournal.enqueue();
            expect(!protectedJournal.flush(), "future format was overwritten");
        }
        {
            Journal rapid(directory / "rapid");
            for (int i = 0; i < 100; ++i) {
                rapid.save.selected = i % 3;
                rapid.save.profiles[i % 3].bestScore = i;
                rapid.enqueue();
            }
            expect(rapid.flush(), "rapid saves failed");
        }
        {
            Journal rapid(directory / "rapid");
            expect(rapid.save.revision == 100 && rapid.save.profiles[0].bestScore == 99 &&
                rapid.save.profiles[2].bestScore == 98, "stale save acknowledged");
        }
        {
            const auto dir = directory / "damaged";
            std::filesystem::create_directory(dir);
            for (int slot : {0, 1}) std::ofstream(dir / ("delivery-" + std::to_string(slot) + ".save")) << "damaged";
            Journal store(dir);
            expect(store.save.revision == 0, "loaded two damaged copies");
            store.enqueue();
            expect(store.flush(), "could not recover after two damaged slots");
            std::string original;
            std::ifstream(dir / "delivery-0.save.damaged.1") >> original;
            expect(original == "damaged", "corrupted copy not preserved");
            std::ofstream(dir / "delivery-1.save") << "BWN4 999";
            store.enqueue();
            expect(!store.flush(), "future save replaced during session");
        }
        {
            const auto dir = directory / "compat";
            std::filesystem::create_directory(dir);
            auto fixture = [&](const char* version, const std::string& data) {
                std::uint32_t hash = 2166136261u;
                for (unsigned char byte : data) hash = (hash ^ byte) * 16777619u;
                std::ofstream(dir / "delivery-0.save", std::ios::binary) << version << ' ' << hash << '\n' << data;
            };
            fixture("BWN1", "1 0 450 1 0 3 3 0 0 0 15 0 0 0 0 0 0");
            {
                Journal store(dir);
                expect(store.save.profiles[0].bridgeUnlocked && store.save.profiles[0].run &&
                    store.save.profiles[0].run->ticks == 15, "BWN1 migration failed");
            }
            for (const std::string run : {"999 0 3 3 0 0 0 0 0 0", "1 8 3 3 0 0 0 0 0 0",
                     "1 0 3 4 0 0 0 0 0 0", "1 0 3 3 0 0 0 0 1 777 0", "1 0 3 3 0 0 0 0 0 1 777",
                     "1 0 3 3 0 0 0 0 0 0 0"}) {
                fixture("BWN2", "1 0 0 1 0 0 " + run + " 0 0 0 0 0 0 0 0");
                Journal store(dir);
                expect(store.save.revision == 0, "invalid checksummed profile loaded");
            }
        }
        Campaign fromStart;
        Pilot agent;
        bool jumped = false, dashed = false, flapped = false, damage = false;
        for (int frame = 0; frame < 2500 && !fromStart.progress.checkpoint; ++frame) {
            fromStart.step(agent.next(fromStart, frame, true));
            for (const auto cue : fromStart.cues) {
                jumped |= cue == Campaign::Cue::jump;
                dashed |= cue == Campaign::Cue::dash;
                flapped |= cue == Campaign::Cue::flap;
                damage |= cue == Campaign::Cue::hurt;
            }
        }
        report("Reached checkpoint", fromStart);
        expect(fromStart.progress.checkpoint && jumped && dashed && flapped && fromStart.progress.coins > 0, "ordinary controls did not reach the checkpoint");
        const auto checkpoint = fromStart.progress;
        {
            Journal save(directory);
            save.save.selected = 1;
            save.save.profiles[1].run = checkpoint;
            save.enqueue();
            save.flush();
            expect(!save.failed(), "checkpoint write failed");
            save.save.profiles[1].bestScore = 7;
            save.enqueue();
            save.flush();
            expect(!save.failed(), "second revision write failed");
        }
        // Simulate an interrupted newest revision and load the previous valid copy.
        {
            std::ofstream bad(directory / "delivery-1.save", std::ios::trunc);
            bad << "interrupted";
        }
        Journal restored(directory);
        expect(restored.save.selected == 1 && !restored.save.profiles[0].run && restored.save.profiles[1].run.has_value(), "profile or backup missing");
        expect(restored.save.profiles[1].bestScore == 0, "corrupt revision did not fall back");
        const auto run = *restored.save.profiles[1].run;
        expect(run.checkpoint == checkpoint.checkpoint && run.collected == checkpoint.collected && run.ticks == checkpoint.ticks, "resume changed checkpoint history");
        Campaign continued(run);
        agent = {};
        for (int frame = 0; frame < 2500 && continued.status == Campaign::Status::playing; ++frame) {
            continued.step(agent.next(continued, frame));
            damage |= std::find(continued.cues.begin(), continued.cues.end(), Campaign::Cue::hurt) != continued.cues.end();
        }
        report("Resumed delivery", continued);
        expect(continued.status == Campaign::Status::cleared, "ordinary controls did not clear the resumed delivery");
        expect(continued.progress.coins >= checkpoint.coins && continued.progress.ticks > checkpoint.ticks, "completion lost checkpoint state");
        std::cout << "Jump, flap, dash, checkpoint, backup recovery, resume, collection and clear passed. Damage observed: "
                  << (damage ? "yes" : "no") << '\n';
        clearBridge();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
