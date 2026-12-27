#include "route-pilot.hpp"
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <set>

using namespace bw;
namespace {
struct Counts {
    int clears = 0, failures = 0, deaths = 0, gems = 0, flags = 0, ticks = 0;
    void report(const char* label) const {
        std::cout << label << " " << clears << " cleared, " << failures << " failed, " << deaths
                  << " deaths, " << flags << " flags, " << gems << " gems, " << ticks << " ticks\n";
    }
};

bool inside(const StageData& stage,float x,float y,float radius,float height) {
    for (const auto& t : stage.terrain) {
        if (t.plank || t.decorative || t.x >= x+radius-.01f || t.x+t.w <= x-radius+.01f) continue;
        if (t.y < y-.01f && t.y+t.h > y-height+.01f) return true;
    }
    return false;
}

struct Obstacles {
    const Campaign& c;
    std::vector<const Entity*> shutters;

    explicit Obstacles(const Campaign& game) : c(game) {
        for (const auto& e : c.entities) if (e.object.kind == ObjectKind::gate) shutters.push_back(&e);
    }

    bool blocked(float x, float y, float radius, float height) const {
        for (const auto* wall : shutters) {
            if (!wall->removed && std::abs(x-wall->x) < wall->object.parameter/2+radius-.01f &&
                y > wall->y+.01f && y-height < wall->y+wall->object.secondary-.01f) return true;
        }
        for (const auto& z : c.stage.channels) {
            if (x+radius <= z.left || x-radius >= z.right || y <= z.top || y-height >= z.bottom) continue;
            for (const auto& post : z.gates) {
                if (std::abs(post.x-x) >= radius+11-.01f) continue;
                const auto gap = post.opening(z.top,z.bottom,c.progress.ticks);
                if (y-height < gap.top-.01f || y > gap.bottom+.01f) return true;
            }
        }
        return false;
    }

    bool overlapsWall() const {
        const auto& p = c.courier;
        if (blocked(p.x,p.y,7,24) || (!c.isClimbing() && inside(c.stage,p.x,p.y,7,24))) return true;
        for (const auto& actor : c.entities) {
            if (actor.removed || actor.object.kind != ObjectKind::enemy) continue;
            const auto kind = actor.object.name;
            const float w = kind=="gator" || kind=="drake" ? 15 : kind=="wisp" ? 13 : 11;
            const float h = kind=="wisp" ? 33 : kind=="plant" ? 24 : kind=="gator" ? 22 : 17;
            if (inside(c.stage,actor.x,actor.y,w,h) || blocked(actor.x,actor.y,w,h)) {
                std::cerr << "Enemy " << kind << " at " << actor.x << "," << actor.y << ' ';
                return true;
            }
        }
        for (const auto& b : c.barrels) {
            if (inside(c.stage,b.x,b.y+7,7,14) || blocked(b.x,b.y+7,7,14)) {
                std::cerr << "Barrel at " << b.x << "," << b.y << ' ';
                return true;
            }
        }
        for (const auto& a : c.sparks) if (blocked(a.x,a.y+4,4,8)) {
            std::cerr << "Spark at " << a.x << "," << a.y << ' ';
            return true;
        }
        return false;
    }
};

void play(const Snapshot& start, Counts& result, bool debug) {
    Campaign c(start);
    const Obstacles obstacles(c);
    const auto& stage = c.stage;
    test::RoutePilot pilot;
    std::set<unsigned> reached;
    const int limit = 60 * std::max(stage.par * 2, 90);
    bool clipped = false;
    for (int i = 0; i < limit && c.status == Campaign::Status::playing; ++i) {
        const auto k = pilot.next(c);
        if (debug && (i % 20 == 0 || k.jump || k.dash)) {
            std::cout << i << " x" << c.courier.x << " y" << c.courier.y
                << " h" << c.progress.hearts << " l" << c.progress.lives << " v" << c.courier.vy
                << " " << k.horizontal << "/" << k.vertical << (k.jump ? " jump" : "") << (k.dash ? " dash" : "")
                << (c.channel() ? " wind" : "") << (c.isClimbing() ? " ladder" : "") << '\n';
        }
        c.step(k);
        if (!clipped && obstacles.overlapsWall()) {
            std::cout << "CLIP " << stage.id << " tick " << i << " x" << c.courier.x << " y" << c.courier.y << '\n';
            clipped = true;
        }
        if (c.progress.checkpoint && c.progress.checkpoint != start.checkpoint) reached.insert(c.progress.checkpoint);
    }
    result.flags += int(reached.size());
    const auto flags = std::ranges::count(stage.objects, ObjectKind::checkpoint, &Object::kind);
    const bool express = !c.progress.deaths && c.progress.ticks <= unsigned(stage.par * 60);
    if (c.status != Campaign::Status::cleared || !c.exitReady() || clipped ||
        (!start.checkpoint && (!express || int(reached.size()) != flags))) {
        std::cout << "FAIL " << stage.id << ' ' << stage.title << " from " << start.checkpoint
                  << " x" << c.courier.x << " y" << c.courier.y
                  << " express " << express << " flags " << reached.size() << "/" << flags
                  << " deaths " << c.progress.deaths << " letters " << c.lettersLeft() << " hits " << c.progress.bossHits << '\n';
        ++result.failures;
    } else ++result.clears;
    result.deaths += c.progress.deaths;
    result.gems += std::popcount(c.gemMask());
    result.ticks += c.progress.ticks - start.ticks;
}

// Deliberately change direction, jump or dash at the wrong time. The courier
// is allowed to lose or miss par here. Going through a wall is always a bug.
bool stress(const Snapshot& start, unsigned trial, std::uint64_t& ticks) {
    Campaign c(start);
    const Obstacles obstacles(c);
    test::RoutePilot pilot;
    std::uint32_t seed = (start.stageId*31u + start.checkpoint + 1337u) * trial;
    auto pick = [&](unsigned range) {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return int(seed % range);
    };
    Input mistake;
    int remaining = 0;
    const int limit = 60 * std::max(60,c.stage.par);
    for (int i=0; i<limit && c.status!=Campaign::Status::cleared; ++i) {
        if (c.status!=Campaign::Status::playing) {
            c.continueDelivery();
            pilot = {};
        }
        if (!remaining && pick(1000)<22) {
            remaining = 1+pick(37);
            mistake.horizontal = float(pick(3)-1);
            mistake.vertical = pick(2)==0 ? 0 : float(pick(2) ? 1 : -1);
            mistake.jump = pick(5)<2;
            mistake.dash = pick(5)==0;
        }
        c.step(pilot.next(c,remaining ? &mistake : nullptr));
        if (remaining) --remaining;
        mistake.jump = mistake.dash = false;
        ++ticks;
        if (c.status!=Campaign::Status::playing) continue;
        const auto& p = c.courier;
        if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.vx) || !std::isfinite(p.vy) ||
            p.x<6.99f || p.x>c.stage.width-6.99f || p.y<0 || c.progress.hearts<1 || c.progress.hearts>3 ||
            c.progress.lives<1 || c.lettersLeft()<0 || c.baron.maxHp<c.progress.bossHits ||
            p.flaps<0 || p.flaps>3 || obstacles.overlapsWall()) {
            std::cerr<<"Bad state on "<<c.stage.title<<" from "<<start.checkpoint<<" trial "<<trial
                     <<" tick "<<i<<" at "<<p.x<<", "<<p.y<<'\n';
            return false;
        }
    }
    return true;
}
}

int main(int argc, char** argv) {
    if (argc==3 && std::string_view(argv[1])=="--stress") {
        const int rounds = std::atoi(argv[2]);
        if (rounds<1 || rounds>1000) return 2;
        std::uint64_t ticks = 0;
        int runs = 0;
        for (const auto& s : content::stages) {
            std::set<unsigned> flags{0};
            for (const auto& o : s.objects) if (o.kind==ObjectKind::checkpoint) flags.insert(o.id);
            for (auto flag : flags) for (int trial=1; trial<=rounds; ++trial) {
                if (!stress(Snapshot{.stageId=s.id, .checkpoint=flag},trial,ticks)) return 1;
                ++runs;
            }
        }
        std::cout<<runs<<" disrupted routes, "<<ticks<<" ticks without invalid states or clipping\n";
        return 0;
    }
    const int selected = argc < 2 ? 0 : std::atoi(argv[1]);
    const unsigned checkpoint = argc < 3 ? 0 : std::strtoul(argv[2],nullptr,10);
    Counts stages, flags;
    for (const auto& stage : content::stages) {
        if (selected && stage.id != selected) continue;
        if (!checkpoint) play(Snapshot{.stageId = stage.id}, stages, selected);
        if (selected && !checkpoint) continue;
        // Worst case for a missed objective: start at the flag with no
        // letters, switches, powerups or previous progress of any kind.
        for (const auto& o : stage.objects) {
            if (o.kind != ObjectKind::checkpoint || (checkpoint && checkpoint != o.id)) continue;
            play(Snapshot{.stageId = stage.id, .checkpoint = o.id}, flags, selected);
        }
    }
    stages.report("From spawn, Express");
    flags.report("From flag");
    return stages.failures || flags.failures || !(stages.clears + flags.clears) ? 1 : 0;
}
