// Use D-pad and button inputs in the full simulation, including enemy AI,
// moving gates and platform timing. No inventory or position is injected.
#include "route-pilot.hpp"
#include "pilot.hpp"
#include <bit>
#include <cstdlib>
#include <iostream>

using namespace bw;
namespace {
struct Collector : test::RoutePilot {
    const Object* target = nullptr;
    const Terrain* deck = nullptr;
    float launchX = 0;
    bool launching = false, launched = false;

    void choose(const Campaign& c) {
        for (const auto& e : c.entities) if (e.object.kind == ObjectKind::gem && !e.removed) {
            if (target != &e.object) launching = launched = false;
            target = &e.object;
            deck = nullptr;
            for (const auto& t : c.stage.terrain)
                if (!t.plank && !t.decorative && t.y >= target->y && (!deck || t.y < deck->y)) deck = &t;
            return;
        }
        target = nullptr;
    }

    Input move(const Campaign& c) {
        choose(c);
        if (!target || c.isClimbing() || c.baron.active()) return next(c);
        const auto& p=c.courier;
        const float dx=target->x-p.x, dy=p.y-target->y;
        if (const auto* z=c.channel()) {
            if (dx < -14 || target->x > z->right || dx > 100) return next(c);
            const bool gate = std::ranges::any_of(z->gates,[&](const auto& g) {
                return g.x >= p.x+17 && g.x < target->x-26;
            });
            if (gate) return next(c);
            Input k{1, dy+p.vy*.14f > 17 && tick-jump >= 9};
            return next(c,&k);
        }
        if (std::ranges::any_of(c.stage.channels,[&](const Channel& z) {
            return z.right > p.x && target->x >= z.left && target->x < z.right && target->y >= z.top && target->y <= z.bottom;
        })) return next(c);
        if (c.stage.route == Route::trail) {
            if (dx > 198 || (c.stage.chapter==1 && dx > 140)) return next(c);
            for (const auto& e : c.entities) {
                if (e.object.kind == ObjectKind::gate && !e.removed && e.x < target->x && e.x > p.x) return next(c);
                // Use the take-off plank when arriving low at a ferry.
                const auto& o=e.object;
                if (o.kind==ObjectKind::mover && o.name=="x" && target->x>o.x+60 && target->x<o.x+160 &&
                    p.x < o.x - 5 && p.y > o.y-58 && !p.grounded && p.vy>0) {
                    Input k{aim(o.x-35-p.x,p.vx)};
                    return next(c,&k);
                }
            }
            for (const auto& e : c.entities) {
                if (e.object.kind!=ObjectKind::updraft && e.object.kind!=ObjectKind::spring) continue;
                if (e.x >= target->x || e.x < target->x-212) continue;
                const bool spring=e.object.kind==ObjectKind::spring;
                if (!launching && ((!launched && dy>90) || (p.grounded && dy>33))) {
                    launchX = e.x + (spring ? 0 : e.object.parameter/2);
                    launching = true;
                }
                if (!launching) break;
                if (spring ? p.vy < -375 : dy < 46) { launching = false; launched = true; break; }
                Input k{aim(launchX-p.x,p.vx),false,false,false,1};
                return next(c,&k);
            }
            for (const auto& t : c.stage.terrain) {
                if (t.plank || t.decorative || target->x<t.x || target->x>=t.x+t.w || t.h!=32) continue;
                const bool low = target->y>t.y+t.h;
                if (!low && target->y<t.y-42) continue;
                if (low && p.y < t.y + t.h + 24) {
                    Input k{aim(t.x-25-p.x,p.vx),false,false,false,1};
                    return next(c,&k);
                }
                if (low) {
                    Input k{aim(dx,p.vx),false,false,c.dashReady() && threat(c,39)};
                    return next(c,&k);
                }
                if (!low && p.y > t.y+48 && p.x>t.x-10) {
                    Input k{-1};
                    return next(c,&k);
                }
            }
            if (dx > 140 && dy < 90 && stuck < 2) return next(c);
        } else if (!deck || deck->y < p.y-5 || deck->y > p.y+127) return next(c);
        const bool press = p.grounded && (dy > 27 || stuck > 8 || (!support(c,p.x+std::copysign(22.f,dx),p.y) && std::abs(dx)>20));
        const bool flap = !p.grounded && p.flaps && p.vy > -35 && dy > 23;
        const bool hop = (press || flap) && tick-jump > 15;
        const bool drop = dy < -10 && p.grounded && std::abs(dx) < 27;
        Input k{aim(dx,p.vx), hop, false, !hop && std::abs(dx)>59 && threat(c,34) && c.dashReady(), drop ? 1.f : 0.f};
        return next(c,&k);
    }
};
}

int main(int argc, char** argv) {
    const int selected = argc < 2 ? 0 : std::atoi(argv[1]);
    int total=0, clears=0, stages=0;
    for (const auto& s : content::stages) {
        if (selected && s.id != selected) continue;
        ++stages;
        Collector pilot;
        Campaign c(Snapshot{.stageId=s.id});
        if (s.id == 3) test::driftTreasures(c);
        int at=0;
        unsigned mask=c.gemMask();
        for (int i=0;i<60*std::max(120,s.par*2) && c.status==Campaign::Status::playing;++i) {
            auto k=pilot.move(c);
            if (selected && (i%20==0 || k.jump || k.dash)) {
                std::cout<<i<<" x"<<c.courier.x<<" y"<<c.courier.y<<" vy"<<c.courier.vy<<" f"<<c.courier.flaps
                         <<" G"<<mask<<" "<<k.horizontal<<"/"<<k.vertical<<(k.jump?" jump":"")<<(k.dash?" dash":"")
                         <<(c.channel()?" wind":"")<<(c.isClimbing()?" ladder":"")<<'\n';
            }
            c.step(k);
            if (mask!=c.gemMask()) {
                mask=c.gemMask();
                at=i;
            }
            if (i-at > 3200 && pilot.target && s.route==Route::trail) break;
        }
        total+=std::popcount(mask);
        if (mask==7 && c.status==Campaign::Status::cleared) ++clears;
        else {
            std::cout<<"MISS "<<s.id<<" "<<s.title<<" mask "<<mask<<" d"<<c.progress.deaths<<" x"<<int(c.courier.x)<<" y"<<int(c.courier.y);
            for (const auto& e : c.entities) if (e.object.kind==ObjectKind::gem && !e.removed) std::cout<<" ("<<int(e.x)<<","<<int(e.y)<<")";
            std::cout<<'\n';
        }
    }
    std::cout<<clears<<"/"<<stages<<" three-gem finishes, "<<total<<"/"<<3*stages<<" gems\n";
    return clears == stages && stages ? 0 : 1;
}
