// Run the real campaign simulation on the handheld without opening a window or a save.
#include "campaign.hpp"
#include "brawl.hpp"
#include "acorn_trail.hpp"
#include "pilot.hpp"
#include "presentation.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

using namespace bw;
static void check(bool ok, const char* message) {
    if (!ok) { std::printf("FAIL %s\n",message); std::exit(1); }
}
static bool heard(const Campaign& game, Campaign::Cue cue) {
    return game.heard(cue);
}
static float height(int held) {
    Campaign game;
    game.step({});
    const float ground=game.courier.y;
    float apex=ground;
    for (int i=0;i<80;++i) {
        game.step({0,i==0,i<held});
        apex=std::min(apex,game.courier.y);
    }
    check(game.courier.grounded && game.courier.y==ground,"jump landing");
    return ground-apex;
}
static void place(Campaign& game,float x,float y) {
    game.courier=Courier{x,y};
}
static void ladders() {
    Snapshot snapshot;
    snapshot.stageId=2;
    Campaign stage(snapshot);
    int count=0;
    for (const Object& obj:stage.stage.objects) {
        if (obj.kind!=ObjectKind::ladder) continue;
        ++count;
        Campaign game(snapshot);
        Campaign bottom(snapshot);
        place(bottom,obj.x,obj.y+obj.parameter);
        bottom.courier.grounded=true;
        bottom.step({.horizontal=1,.vertical=1});
        check(bottom.courier.x>obj.x && bottom.courier.y==obj.y+obj.parameter,
            "diagonal exit trapped or dropped courier at ladder base");
        place(game,obj.x+8,obj.y+obj.parameter);
        for (int i=0;i<96;++i) game.step({.vertical=-1});
        check(!game.isClimbing() && game.courier.grounded && game.courier.y==obj.y,"ladder top");
        game.step({.vertical=1});
        check(game.isClimbing(),"ladder descent");
        for (int i=0;i<20;++i) game.step({.vertical=1});
        float y=game.courier.y;
        game.step({});
        check(game.isClimbing() && game.courier.y==y,"stationary grip");
        game.step({.jump=true,.jumpHeld=true,.vertical=-1});
        check(!game.isClimbing() && game.courier.vy<0,"jump off ladder");
        game.step({.jumpHeld=true,.vertical=-1});
        check(!game.isClimbing() && game.courier.vy<0,"held up grabbed ladder again during jump");
    }
    check(count==6,"bridge ladders");
    std::printf("%d ladder ascents, descents, grips and jumps passed\n",count);
}
static void powers() {
    int count=0;
    for (int id:{1,2,3}) {
        Snapshot s;
        s.stageId=id;
        for (const Object& obj:Campaign(s).stage.objects) {
            if (obj.kind!=ObjectKind::powerup) continue;
            Campaign game(s);
            place(game,obj.x,obj.y+8);
            game.step({});
            check(heard(game,Campaign::Cue::magic),"power pickup");
            Campaign restored(game.progress);
            check(game.saveRequested() && restored.progress.boosts == game.progress.boosts,
                  "pickup should survive checkpoint recovery");
            if (obj.name=="priority") check(game.progress.score==40,"double coin value");
            else if (obj.name=="swift") check(game.swiftTicks()>0,"Swift activation");
            else if (obj.name=="shield") {
                check(game.hasShield(),"shield activation");
                for (int i=0;i<74;++i) game.step({});
                game.barrels.push_back({game.courier.x,game.courier.y-10,0,0,0,"standard"});
                game.step({});
                check(!game.hasShield() && game.progress.hearts==3,"shield absorption");
            } else if (obj.name=="triple") check(game.courier.flaps==3,"third flap");
            else if (obj.name=="life") check(game.progress.lives==4,"extra life");
            else if (obj.name=="nova") check(!game.progress.defeated.empty(),"nova defeat");
            else if (obj.name=="magnet") {
                const auto start=game.progress.coins;
                for (int i=0;i<22;++i) game.step({});
                check(game.progress.coins>start,"magnet attraction");
            } else check(false,"unknown power");
            check(std::count(game.progress.collected.begin(),game.progress.collected.end(),obj.id)==1,"pickup identity");
            ++count;
        }
    }
    check(count==9,"all authored powerups");
    std::printf("%d powerups passed\n",count);
}
static void driftChecks() {
    Snapshot s;
    s.stageId=3;
    Campaign c(s);
    int gems=0,crystals=0;
    for(const auto& o:c.stage.objects) {
        if(o.kind!=ObjectKind::gem && o.kind!=ObjectKind::windCrystal) continue;
        Campaign game(s);
        place(game,o.x,o.y+10);
        game.step({});
        check(std::count(game.progress.collected.begin(),game.progress.collected.end(),o.id)==1,"wind pickup identity");
        if(o.kind==ObjectKind::gem) { ++gems; check(heard(game,Campaign::Cue::gem),"Drift gem"); }
        else { ++crystals; check(heard(game,Campaign::Cue::magic),"crystal"); }
    }
    check(gems==3 && crystals==3,"Drift collectibles");
    place(c,575,256);
    c.step({.horizontal=1,.dash=true});
    check(c.channel(),"ground to channel");
    for(int i=0;i<65;++i) c.step({.jump=i%12==0});
    check(c.waitingAtGate() && c.courier.x==670 && c.progress.hearts==3,"pillar pass-through or damage");
    for(int tick=0;tick<75;++tick) c.step({});
    check(c.courier.x>706,"descent did not release from gate");
    // Enter at a second phase of the oscillating gates. From here only
    // run, jump and dash inputs drive the whole level, including all gems.
    Campaign route(s);
    test::driftTreasures(route);
    check(std::count_if(route.entities.begin(),route.entities.end(),[](const auto& e) {
        return e.object.kind==ObjectKind::gem && e.removed;
    })==3 && !route.progress.deaths && route.progress.coins>=40 &&
              route.progress.lives==3+route.progress.coins/40,"three-gem route and 40-acorn bonus");
    auto retry=route.progress;
    retry.lives=1;
    Campaign death(retry);
    const auto checkpoint=death.courier.x;
    check(retry.checkpoint && checkpoint>1300,"missing checkpoint");
    death.courier.y=death.stage.height+80;
    death.step({});
    check(death.status==Campaign::Status::gameOver,"pit defeat");
    death.continueDelivery();
    check(death.status==Campaign::Status::playing && death.courier.x==checkpoint &&
        death.progress.score==0 && death.progress.collected==retry.collected,"Cloudvine Continue");
    std::puts("Cloudvine entrance, gates, six pickups, three-gem clear and Continue passed");
}
static void hazards() {
    Campaign game;
    for (int i=0;i<80;++i) game.step({});
    check(!game.protectedNow() && game.courier.grounded,"hazard setup");
    const auto x=game.courier.x, y=game.courier.y;
    game.barrels.push_back({x+8,y-8,0,0,0,"standard"});
    game.step({});
    check(game.progress.hearts==2 && heard(game,Campaign::Cue::hurt),"side hit");
    check(!game.courier.grounded && game.courier.vy<0,"grounded during knockback");
    game.step({});
    check(game.progress.hearts==2,"consecutive damage");
    Campaign bounce;
    bounce.barrels.push_back({x+32,y-12,0,300,56,"bouncing"});
    bounce.step({});
    check(bounce.barrels.front().vy<0,"missed bounce after airborne timer");
    Campaign dash;
    dash.barrels.push_back({x+10,y-8,0,0,0,"standard"});
    dash.step({.dash=true});
    check(dash.barrels.empty() && heard(dash,Campaign::Cue::stomp),"dash smash");
    Campaign stomp;
    stomp.courier.y=y-17;
    stomp.courier.vy=150;
    stomp.barrels.push_back({x,y-8,0,0,0,"standard"});
    stomp.step({});
    check(stomp.barrels.empty() && stomp.courier.vy<0 && heard(stomp,Campaign::Cue::stomp),"stomp rebound");
    std::puts("Barrel contact, immunity, bounce, dash and stomp passed");
}
static void windChannels() {
    const auto channels=Campaign(Snapshot{.stageId=3}).stage.channels;
    check(channels.size()==2,"channel count");
    int moving=0, passed=0;
    auto traverse=[&](const Channel& zone, float entryY, std::initializer_list<int> taps) {
        Courier p{zone.left,entryY};
        int cooldown=0;
        check(zone.gates.size()==5,"gate count");
        for(const auto& gate:zone.gates) {
            const auto open=gate.opening(zone.top,zone.bottom,0);
            check(!open.blocked({gate.x,open.top+24}) && !open.blocked({gate.x,open.bottom}),
                "boundary blocked");
            check(open.blocked({gate.x,open.top+23}) && open.blocked({gate.x,open.bottom+1}),
                "gate collision missing");
            if(gate.amplitude) {
                ++moving;
                check(std::abs(gate.opening(zone.top,zone.bottom,100).top-open.top)>1,
                    "moving gate frozen");
            }
        }
        int tick=0;
        while (p.x<zone.right && ++tick<=500) {
            const bool tap=std::ranges::find(taps,tick)!=taps.end();
            const float last=p.x;
            check(content::motion.step(zone,p,cooldown,tap)==tap,"flap rejected");
            check(p.y>=zone.top+24 && p.y<=zone.bottom-4,"outside channel");
            for(const auto& gate:zone.gates) {
                check(!gate.opening(zone.top,zone.bottom,tick).blocked(p),"flight route hit gate");
                if(last<gate.x && p.x>=gate.x) ++passed;
            }
        }
        check(p.x>=zone.right && p.y<=260,"flight exit below landing");
    };
    traverse(channels[0],256,{43,100,119,142,172,188,258,279,289,323,349,362,373});
    traverse(channels[1],288,{35,84,105,123,144,191,208,219,233,246,287,309,321,333,346});
    check(moving==4 && passed==10,"missing flight coverage");
    std::puts("Cloudvine two flight channels, 10 gates including 4 moving passed");
}
static void soak() {
    Snapshot save;
    save.stageId=2;
    Campaign game(save);
    int continues=0;
    size_t peak=0;
    // One simulated hour of ground play underneath all five spawners.
    for(int tick=0;tick<216000;++tick) {
        if(game.status==Campaign::Status::gameOver) {
            game.continueDelivery();
            check(game.progress.lives==3 && game.progress.hearts==3 &&
                game.progress.score==0 && game.barrels.empty(),"Continue reset");
            ++continues;
        }
        check(game.status==Campaign::Status::playing,"soak left gameplay");
        game.step({.horizontal=tick%360<180 ? 1.f : -1.f,.jump=tick%127==0,
            .jumpHeld=tick%127<12,.dash=tick%239==0});
        peak=std::max(peak,game.barrels.size());
        check(std::isfinite(game.courier.x) && std::isfinite(game.courier.y) &&
            game.barrels.size()<=48 && game.progress.collected.size()<=game.entities.size(),
            "simulation escaped authored bounds");
    }
    check(continues>=5 && peak>=10,"insufficient barrel exposure");
    std::printf("216000 ticks, %d Continues, %zu peak barrels\n",continues,peak);
}
static void brawlChecks() {
    for(int pick=0;pick<5;++pick) for(int difficulty=0;difficulty<3;++difficulty)
        for(int arena=0;arena<3;++arena) for(int race=0;race<2;++race) {
            Brawl m({pick,(pick+1)%5,arena,difficulty,race});
            for(int t=0;t<14000 && m.winner<0;++t) {
                auto& player=m.fighters[0];
                float delta=m.fighters[1].x-player.x;
                float move=player.x<130?1:player.x>350?-1:delta>24?1:delta<-24?-1:0;
                m.step({move,0,t%110==0,false,true});
            }
            check(m.winner>=0 && (m.ticks>=5400 || !race),"Brawl timed out or ended early");
            check(m.fighters[0].kos+m.fighters[1].kos>0,"No Brawl ring-outs");
        }
    Brawl m({});
    m.countdown=0;
    auto& a=m.fighters[0];
    auto& b=m.fighters[1];
    b.x=a.x+24;
    b.windup=1; b.cooldown=15;
    m.step({0,1,false,true});
    check(m.parried && b.stun && !a.damage,"parry");
    m.step({0,0,false,false,true});
    for(int i=0;i<4;++i) m.step({});
    check(b.damage==10,"counterattack");
    a.dash=0;
    m.step({0,-1,false,true});
    check(a.vy<0 && !a.lift,"recovery");
    a.stocks=b.stocks=1;
    a.y=b.y=380;
    m.step({});
    check(m.sudden && m.winner<0 && a.damage==300 && b.damage==300,"simultaneous KO");
    m.countdown=0;
    b.y=380;
    m.step({});
    check(m.winner==0,"sudden winner");
    Brawl race({0,4,1,2,1});
    race.countdown=0;
    race.ticks=5399;
    race.step({});
    check(race.sudden && race.winner<0,"tied race");
    std::puts("90 Brawl matches, parry, counter, recovery and sudden death passed");
}
static void presentation() {
    for(int half=0;half<288*4;++half) {
        float offset=half*.5f;
        check(layerX(offset,0)+288==layerX(offset,1) && layerX(offset,1)+288==layerX(offset,2),"background seam");
    }
    StickVertical axis;
    check(!axis.sample(.51f) && axis.sample(.53f)==1 && axis.sample(.47f)==1 &&
        axis.sample(.34f)==0 && axis.sample(-.6f)==-1 && axis.sample(.4f)==0,"stick hysteresis");
    check(scrollSample(10,500,168,.5f)==500 && scrollSample(10,11,0,.5f)==11,
        "no scroll through respawns or walls");
    int doubled=0;
    float last=0;
    for (int i=1;i<=551;++i) {
        const float ticks=i*60.f/55.131f;
        const int n=int(ticks);
        doubled+=n-int((i-1)*60.f/55.131f)==2;
        const float x=scrollSample((n-1)*2.8f,n*2.8f,168,ticks-n);
        if(i>1) check(std::abs(x-last-168.f/55.131f)<.001f,"uneven scroll at panel cadence");
        last=x;
    }
    check(doubled>=48,"missing catch-up coverage");
}
int main() {
    presentation();
    brawlChecks();
    windChannels();
    driftChecks();
    hazards();
    soak();
    const float tap=height(1),full=height(60);
    std::printf("Ground jump tap %.2f held %.2f\n",tap,full);
    check(tap>20 && full>tap && full<100,"jump range");
    powers();
    ladders();
}
