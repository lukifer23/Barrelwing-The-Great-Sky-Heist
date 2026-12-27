#include "isolated.hpp"
#include "acorn_trail.hpp"
#include "journal.hpp"
#include "pilot.hpp"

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

using namespace bw::test;

void clearBridge() {
    Campaign bridge(Snapshot{.stageId = 2});
    pilotBridge(bridge,[&](Input input) { bridge.step(input); });
}

}

int main(int argc, char** argv) {
    try {
        expect(argc == 2, "verification requires an isolated save directory");
        const auto directory = newVerificationDirectory(argv[1]);
        {
            const auto future = directory / "future";
            std::filesystem::create_directory(future);
            std::ofstream(future / "delivery-0.save") << "BWN99 123";
            Journal protectedJournal(future);
            protectedJournal.enqueue();
            expect(!protectedJournal.flush(), "future format was overwritten");
        }
        {
            const auto folder = directory / "retry";
            const auto blocked = folder / "delivery-0.save";
            std::filesystem::create_directories(blocked);
            Journal retry(folder);
            retry.enqueue();
            expect(!retry.flush(), "obstruction accepted as a save slot");
            std::filesystem::rename(blocked, directory / "cleared");
            retry.enqueue();
            expect(retry.flush(), "retry still blocked after access restored");
        }
        {
            const auto folder = directory / "boosts";
            const Boosts boosts{true, 202, 167, 599, 555, 88};
            Journal writer(folder), stale(folder);
            writer.save.profiles[1].run = Snapshot{.boosts=boosts};
            writer.enqueue();
            expect(writer.flush(), "could not save active pickup effects");
            stale.save.selected = 2;
            stale.enqueue();
            expect(!stale.flush() && stale.newerSave(), "parallel session overwrote newer progress");
            writer.save.profiles[1].run->boosts.coat = 1000000;
            for (int i=0; i<2; ++i) {
                writer.enqueue();
                expect(!writer.flush(), "invalid run promoted over a good save");
            }
            Journal reader(folder);
            const auto& run = reader.save.profiles[1].run;
            expect(run && reader.save.selected == 0 && reader.save.revision == 1 && run->boosts == boosts,
                   "lost active pickup effects or accepted stale journal");
            Campaign resumed(*run);
            expect(resumed.courier.flaps == 3 && resumed.hasShield(), "resume omitted effects");
            resumed.step({});
            expect(resumed.progress.boosts == Boosts{true,201,166,598,554,87}, "resume reset pickup timers");
            resumed.courier.y = resumed.stage.height + 70;
            resumed.step({});
            expect(resumed.progress.deaths == 1 && resumed.progress.boosts == Boosts{}, "death retained pickup timers");
            std::cout << "Pickup resume, invalid revision, stale writer and startup retry passed\n";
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
            std::ofstream(dir / "delivery-1.save") << "BWN8 999";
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
            fixture("BWN4","1 0 450 0 1 888 1 3 4290 12 23 1 55 99 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0");
            {
                Journal old(dir);
                expect(old.save.profiles[0].courseBest(55)==99 && old.save.profiles[0].sprintBest[1]==23,"BWN4 migration");
                old.save.profiles[0].wins=7;
                old.save.swapAttack=true;
                old.enqueue();
                expect(old.flush(),"BWN7 save");
            }
            {
                Journal updated(dir);
                expect(updated.save.swapAttack && updated.save.profiles[0].wins==7 &&
                    updated.save.profiles[0].best(3)==4290 && updated.save.profiles[0].courseBest(55)==99,"BWN7 reload");
            }
            std::filesystem::remove(dir/"delivery-1.save");
            const std::string emptyPlayer = "0 0 0 0 0 0 0 0 0 1 0 1 0 0 0 0 0 0\n";
            fixture("BWN5", "4 1 1 1\n450 0 1 888 1 3 4290 12 23 1 55 99 2 1 0 2 1 3 1 4 1 2\n"
                "450 1 1 888 0 0 0 0 0 1 0 1 0 0 0 0 0 0\n3 0 3 2 0 0 0 312 0 0\n" + emptyPlayer);
            {
                Journal old(dir);
                const auto& p = old.save.profiles[0];
                const auto& r = old.save.profiles[1].run;
                expect(p.cleared() == 3 && content::stages[p.cleared()].id == 19 && !p.gemTotal(),
                    "BWN5 did not unlock Postroot after Drift");
                expect(old.save.selected == 1 && old.save.swapAttack && old.save.showFps &&
                    p.courseBest(55) == 99 && p.setup.player == 2 && p.wins == 3 && r && r->stageId == 3 &&
                    r->ticks == 312 && r->damage, "BWN5 migration lost settings, records or a run");
                old.enqueue();
                expect(old.flush(),"failed to upgrade BWN5");
            }
            {
                Journal upgraded(dir);
                expect(upgraded.save.revision == 5 && upgraded.save.profiles[0].best(3) == 4290 &&
                    upgraded.save.profiles[1].run->hearts == 2, "failed to reload upgraded BWN5");
            }
            std::filesystem::remove(dir/"delivery-1.save");
            fixture("BWN3","1 0 450 0 1 888 1 3 4290 0 0 0 0 0 0 0 0 0 0");
            {
                Journal old(dir);
                expect(old.save.profiles[0].best(3)==4290,"BWN3 migration lost Drift");
            }
            fixture("BWN2","1 0 450 0 1 888 0 0 0 0 0 0 0 0");
            {
                Journal old(dir);
                expect(old.save.profiles[0].best(2)==888,"BWN2 migration lost Bridge");
            }
            // Use properly checksummed expanded records to separate field
            // validation failures from the damaged-file recovery checks.
            const auto expanded = [&](const std::string& awards, const std::string& run, bool valid) {
                fixture("BWN6", "5 0 0 0\n450 1 1 888 0 0 0 0 0 1 0 1 0 0 0 0 0 0\n" +
                    awards + "\n" + run + "\n" + emptyPlayer + "0\n" + emptyPlayer + "0\n");
                Journal store(dir);
                expect(store.save.revision == (valid ? 5u : 0u), "BWN6 field validation failed");
            };
            const std::string goodMark = "1 1 370 7 1 1";
            const std::string goodRun = "3 0 3 2 0 0 0 312 0 1 0 0";
            expanded(goodMark, goodRun, true);
            for (const auto* awards : {"1 1 0 7 1 1", "1 1 370 8 1 1", "1 249 370 7 1 1",
                                       "2 1 370 7 1 1 1 380 6 1 1"})
                expanded(awards, goodRun, false);
            for (const auto* run : {"3 0 3 2 0 0 0 312 -1 0 0 0", "3 0 3 2 0 0 0 312 1 0 0 0",
                                    "3 0 3 2 0 0 0 312 0 -1 0 0", "19 0 3 2 0 0 0 312 0 0 0 0"})
                expanded(goodMark, run, false);
            for (const std::string run : {"999 0 3 3 0 0 0 0 0 0", "1 8 3 3 0 0 0 0 0 0",
                     "1 0 3 4 0 0 0 0 0 0", "1 0 3 3 0 0 0 0 1 777 0", "1 0 3 3 0 0 0 0 0 1 777",
                     "1 0 3 3 0 0 0 0 0 0 0"}) {
                fixture("BWN2", "1 0 0 1 0 0 " + run + " 0 0 0 0 0 0 0 0");
                Journal store(dir);
                expect(store.save.revision == 0, "invalid checksummed profile loaded");
            }
        }
        {
            const auto wind=directory/"drift";
            {
                Journal saves(wind);
                Campaign game(Snapshot{.stageId=3});
                pilotDrift(game,[&](Input in){ game.step(in); },true);
                for(auto& profile:saves.save.profiles) {
                    profile.complete(1,100);
                    profile.complete(2,200);
                    profile.run=game.progress;
                }
                saves.enqueue();
                expect(saves.flush(),"Cloudvine journal write");
            }
            {
                Journal saves(wind);
                for(auto& profile:saves.save.profiles) {
                    expect(profile.run && profile.run->stageId==3 && profile.run->checkpoint,"Cloudvine checkpoint read");
                    Campaign game(*profile.run);
                    pilotDrift(game,[&](Input in){ game.step(in); });
                    profile.complete(3,game.progress.score);
                    profile.run.reset();
                }
                saves.enqueue();
                expect(saves.flush(),"Cloudvine record write");
            }
            Journal check(wind);
            for(auto& profile:check.save.profiles)
                expect(profile.best(3)>0 && !profile.run && profile.best(2)==200,"Cloudvine record read");
        }
        {
            const auto scores=directory/"scores";
            {
                Journal j(scores);
                auto& profile=j.save.profiles[2];
                profile.sprintBest={300,400};
                profile.run=Snapshot{};
                for(int i=0;i<13;++i) profile.recordCourse(i,100+i);
                profile.recordCourse(2,800);
                profile.recordCourse(2,500);
                j.enqueue();
                expect(j.flush(),"save family records");
            }
            Journal saved(scores);
            const auto& p=saved.save.profiles[2];
            expect(p.run && p.sprintBest[1]==400 && p.family.size()==12 &&
                   !p.courseBest(0) && p.courseBest(2)==800 && saved.save.profiles[0].family.empty(),
                   "family eviction, profile or campaign isolation");
        }
        {
            Campaign idle;
            for(int i=0;i<3600;++i) {
                idle.step({});
                expect(!idle.saveRequested(), "idle ticks requested a card write");
            }
            expect(idle.progress.ticks==3600, "idle test stopped advancing");
            for(int i=0;i<35;++i) idle.step({1});
            expect(!idle.progress.collected.empty(), "pickup test missed all objects");
            for(int i=0;i<150 && !idle.saveRequested();++i) idle.step({});
            expect(idle.saveRequested(), "pickup never requested a save");
            idle.acknowledgeSave();
            for(int i=0;i<450;++i) {
                idle.step({});
                expect(!idle.saveRequested(), "clean progress kept requesting saves");
            }
        }
        {
            Campaign ground;
            ground.step({});
            ground.step({1,true,true,true});
            expect(ground.dashing() && ground.courier.vy < -300 && ground.courier.flaps==2,
                   "ground dash jump consumed an air flap");
            ground.step({1,true,true});
            expect(ground.courier.flaps==1, "air flap unavailable after a dash jump");
        }
        Campaign fromStart;
        Pilot agent;
        bool jumped = false, dashed = false, flapped = false, damage = false;
        for (int frame = 0; frame < 2500 && !fromStart.progress.checkpoint; ++frame) {
            fromStart.step(agent.next(fromStart, frame, true));
            for (const auto& event : fromStart.cues) {
                const auto cue = event.cue;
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
            damage |= continued.heard(Campaign::Cue::hurt);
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
