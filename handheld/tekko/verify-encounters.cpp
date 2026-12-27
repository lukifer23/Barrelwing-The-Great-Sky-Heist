// Focused mechanics fixtures. verify-routes and verify-gems separately
// prove the whole deliveries with ordinary controller inputs from spawn.
#include "acorn_trail.hpp"
#include "isolated.hpp"
#include "journal.hpp"
#include "navigation.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace bw;
using K = ObjectKind;

void require(bool condition, const char* reason) {
    if (!condition) throw std::runtime_error(reason);
}

struct Fixture {
    Campaign game;
    Entity& target;
    static int find(K kind, std::string_view name) {
        for (const auto& s : content::stages) if (s.chapter > 1) {
            for (const auto& o : s.objects)
                if (o.kind == kind && (name.empty() || o.name == name)) return s.id;
        }
        throw std::runtime_error("Missing encounter");
    }
    explicit Fixture(K kind, std::string_view name = {})
        : game(Snapshot{.stageId=find(kind,name)}),
          target(*std::ranges::find_if(game.entities,[&](const auto& actor) {
              return actor.object.kind == kind && (name.empty() || actor.object.name == name);
          })) {
        for (auto& e : game.entities) if (&e != &target && e.object.kind != K::gate) e.removed = true;
    }
    void wait(int frames) {
        while (frames-- > 0) game.step({});
    }
    void at(float dx=0, float dy=0) { game.courier = {target.x+dx,target.y+dy}; }
};

void directions() {
    using Step = TowerGuide::Step;
    int offices = 0, paths = 0, descents = 0;
    for (const auto& s : content::stages) {
        if (s.route == Route::trail) continue;
        if (s.route == Route::descent) {
            Campaign game(Snapshot{.stageId=s.id});
            for (const auto& t : s.terrain) {
                if (t.plank || t.decorative) continue;
                game.courier = {t.x+t.w/2,t.y};
                const auto hint = towerGuide(game);
                if (hint.target->y == t.y) require(hint.step == Step::walk,"Missed door at bottom of descent");
                else require(hint.label(game)==(t.x>0 ? "DROP LEFT" : "DROP RIGHT"),"Descent into a dead end");
                ++descents;
            }
            continue;
        }
        const bool post = s.route == Route::post;
        if (post) ++offices;
        for (int mask=0; mask<(post ? 8 : 1); ++mask) {
            Snapshot saved{.stageId=s.id};
            int bit=1;
            for (const auto& o : s.objects) if (o.kind==K::letter) {
                if (mask&bit) saved.collected.push_back(o.id);
                bit<<=1;
            }
            Campaign game(saved);
            for (const auto& t : s.terrain) {
                if (t.decorative) continue;
                for (float x : {t.x+8,t.x+t.w-8}) {
                    auto& p=game.courier;
                    p={x,t.y};
                    p.grounded=true;
                    ++paths;
                    // Follow the displayed steps from either side of every
                    // ledge. Each instruction must advance toward the goal.
                    for (int i=0; ; ++i) {
                        const auto hint=towerGuide(game);
                        require(hint.label(game).size()<=25,"Direction hits the progress bar");
                        require(i<=hint.count+1 || hint.step==Step::walk,"Cyclic directions");
                        const bool mail = post && mask!=7;
                        require(hint.target->kind==(mail ? K::letter : K::exit),"Wrong destination");
                        if (mail) require(std::ranges::find(saved.collected,hint.target->id)==saved.collected.end(),
                                          "Pointed to collected mail");
                        if (hint.target->y==hint.floor) {
                            require(hint.step==Step::walk && hint.x==hint.target->x,"Walked past a destination");
                            break;
                        }
                        require(hint.step==Step::ladder && hint.up==(hint.target->y<hint.floor),"Missing ladder directions");
                        require(post || (hint.rung>0 && hint.rung<=hint.count),"Invalid rung number");
                        const auto it=std::ranges::find_if(s.objects,[&](const Object& o){
                            return o.kind==K::ladder && o.x==hint.x && (hint.up ? o.y+o.parameter : o.y)==hint.floor;
                        });
                        require(it!=s.objects.end(),"Directions to an unavailable ladder");
                        p.x=it->x;
                        p.y=hint.floor;
                        require(towerGuide(game).direction(p)==(hint.up ? "UP" : "DOWN"),"Missed climb cue");
                        p.y=hint.up ? it->y : it->y+it->parameter;
                    }
                }
            }
        }
    }
    require(offices==20 && descents>0,"Missing tower audits");
    std::cout<<paths<<" tower directions including all letter sets and "<<descents<<" descent floors passed\n";
}

void movingGround() {
    Fixture spring(K::spring);
    spring.at();
    spring.game.step({});
    require(spring.game.courier.vy <= -450 && !spring.game.courier.grounded, "Weak spring");
    spring.wait(36);
    require(spring.target.y-spring.game.courier.y > 135,"Spring cut by releasing A");

    Fixture draft(K::updraft);
    draft.at(draft.target.object.parameter/2,draft.target.object.secondary);
    draft.wait(36);
    require(draft.game.courier.y < draft.target.y+draft.target.object.secondary-90,"No hands-off updraft");

    for (const auto axis : {"x","y"}) {
        Fixture mover(K::mover,axis);
        mover.at();
        mover.wait(42);
        const auto& p = mover.game.courier;
        require(p.grounded && std::abs(p.y-mover.target.y)<.01f && std::abs(p.x-mover.target.x)<.01f,
                "Unstable moving platform");
        require(std::hypot(p.x-mover.target.object.x,p.y-mover.target.object.y)>4,"Stationary lift");
        mover.game.step({.jump=true,.jumpHeld=true});
        require(!p.grounded && p.vy<0 && p.flaps==2,"Lift jump lost a flap");
    }
    Fixture belt(K::conveyor);
    belt.at();
    belt.wait(31);
    require(std::abs(belt.game.courier.x-belt.target.x-belt.target.object.secondary*.5f)<.02f,"Wrong belt speed");
    // The first belt in the old mill also spans a gap in the floor.
    Campaign mill(Snapshot{.stageId=4});
    mill.courier={1250,284,0,300};
    mill.step({});
    require(mill.courier.grounded && mill.courier.y==288,"Fell through a visible belt");

    Fixture crack(K::fallingPlatform);
    crack.at();
    crack.wait(15);
    require(crack.target.timer && !crack.target.removed,"No cracking warning");
    crack.wait(15);
    require(crack.target.removed,"Fragile platform never fell");
    crack.game.courier={crack.game.stage.spawnX,crack.game.stage.spawnY};
    crack.wait(270);
    require(!crack.target.removed,"No way to retry a crumbled crossing");
    std::cout<<"Springs, drafts, ferries, lifts, belts and returning planks passed\n";
}

void enemyBehavior() {
    for (const auto name : {"ant", "slug", "crawler"}) {
        Fixture enemy(K::enemy,name);
        enemy.at(0,-19);
        enemy.game.courier.vy=210;
        enemy.game.step({});
        require(enemy.target.removed && enemy.game.courier.vy<0 && !enemy.game.courier.grounded,"Stomp rebound");
        const Campaign reloaded(enemy.game.progress);
        require(std::ranges::any_of(reloaded.entities,[&](const Entity& e) {
            return e.object.id==enemy.target.object.id && e.removed;
        }),"Stomped enemy reappeared on reload");
    }
    for (const auto name : {"plant","gator"}) {
        Fixture hazard(K::enemy,name);
        hazard.wait(80);
        hazard.at(0,-18);
        hazard.game.courier.vy=185;
        hazard.game.step({});
        require(!hazard.target.removed && hazard.game.progress.hearts==2,"Unsafe stomp did not hurt");
    }
    Fixture guard(K::enemy,"gator");
    for (int hit=1;hit<=3;++hit) {
        guard.at(-8,0);
        guard.game.step({.horizontal=1,.dash=true});
        require(guard.target.hits==hit && guard.target.removed==(hit==3),"Guard armor");
        guard.wait(7);
        require(guard.target.hits==hit,"One dash consumed multiple armor points");
        guard.game.courier={guard.game.stage.spawnX,guard.game.stage.spawnY};
        guard.wait(52);
    }
    Fixture wisp(K::enemy,"wisp");
    wisp.at(-74,0);
    wisp.game.step({});
    require(wisp.target.timer>=30 && wisp.game.sparks.empty(),"Wisp warning missing");
    const auto x0=wisp.target.x, y0=wisp.target.y-20;
    const auto dx=wisp.target.targetX-x0, dy=wisp.target.targetY-y0;
    wisp.at(80,-32); // Move behind it after the warning.
    wisp.wait(wisp.target.timer);
    require(wisp.game.sparks.size()==1 && wisp.target.timer<0,"Wisp projectile or cooldown");
    const auto& shot=wisp.game.sparks.front();
    require(shot.vx<0 && std::abs(shot.vx*dy-shot.vy*dx)<.01f &&
            wisp.target.x==x0 && wisp.target.y-20==y0,"Wisp retargeted a marked shot");
    wisp.target.removed=true;
    wisp.wait(181);
    require(wisp.game.sparks.empty(),"Wisp projectile never expired");
    Campaign intercept;
    for (auto& entity : intercept.entities) entity.removed=true;
    for (int i=0;i<80;++i) intercept.step({});
    const auto p = intercept.courier;
    intercept.sparks.push_back({p.x+11,p.y-12,-115,0,0});
    intercept.step({.horizontal=1,.dash=true});
    require(intercept.sparks.empty() && intercept.progress.hearts==3 && intercept.heard(Campaign::Cue::stomp),
            "Dash failed to clear an incoming spark");
    intercept.sparks.push_back({p.x,p.y-3,0,120,0});
    intercept.step({});
    require(intercept.sparks.empty(), "A spark sank through a floor edge");
    Fixture drake(K::enemy,"drake");
    drake.at(-65,0);
    drake.game.step({});
    require(drake.target.timer>0,"Drake did not warn");
    drake.at(-12,-3);
    drake.game.step({.horizontal=1,.dash=true});
    require(drake.target.hits==1 && drake.target.timer<0 && drake.target.hitDelay>0,
            "Hitting the armor did not interrupt the charge");
    for (const auto name : {"drake","diver"}) {
        Fixture attacker(K::enemy,name);
        attacker.at(-70,20);
        attacker.game.step({});
        const int warning=attacker.target.timer;
        const float lane=attacker.target.targetY, x=attacker.target.x;
        require(warning>=30 && attacker.target.facing==-1,"Missing charge warning");
        attacker.at(100,-25);
        attacker.wait(warning);
        require(attacker.target.x==x && attacker.target.targetY==lane && attacker.target.facing==-1,"Charge retargeted after warning");
        const float markedY=attacker.target.chargeY(10);
        attacker.wait(10);
        require(attacker.target.x < x-30 && std::abs(attacker.target.y-markedY)<.01f,
                "Charge did not follow the warning");
        attacker.game.courier = {attacker.game.stage.spawnX,attacker.game.stage.spawnY};
        attacker.wait(180);
        require(std::abs(attacker.target.x-attacker.target.object.x)<60,"Attacker did not return to patrol");
    }
    std::cout<<"Stomps, armor, contact damage, attack warnings, projectiles and pursuit passed\n";
}

void missions() {
    for (const auto kind : {K::steam, K::lightning}) {
        Fixture weather(kind);
        auto& c=weather.game;
        const auto& o=weather.target.object;
        weather.wait(80);
        while (weatherPhase(o,c.progress.ticks+1)!=WeatherPhase::warning) c.step({});
        weather.at();
        while (weatherPhase(o,c.progress.ticks+1)==WeatherPhase::warning) c.step({});
        require(c.progress.hearts==3 && weatherPhase(o,c.progress.ticks+1)==WeatherPhase::active,"Warning caused damage");
        c.step({});
        require(c.progress.hearts==2 && c.progress.damage==1,"Active hazard missed");
        weather.at();
        weather.wait(6);
        require(c.progress.hearts==2,"Repeated hazard damage");
    }
    Fixture coat(K::powerup,"stormcoat");
    coat.at(0,8);
    coat.game.step({});
    require(coat.game.coatTicks()>120,"Coat duration");
    auto& level=coat.game;
    auto hazard=std::ranges::find_if(level.entities,[](const Entity& e){return e.object.kind==K::lightning || e.object.kind==K::steam;});
    require(hazard!=level.entities.end(),"No weather for coat");
    hazard->removed=false;
    coat.wait(80);
    while (weatherPhase(hazard->object,level.progress.ticks+1)!=WeatherPhase::active) level.step({});
    level.courier={hazard->x,hazard->y};
    level.step({});
    require(!level.protectedNow() && level.progress.hearts==3 && level.coatTicks(),"Coat did not block weather");

    Fixture lamp(K::lever);
    const auto gate=std::ranges::find_if(lamp.game.entities,[&](const Entity& e) {
        return e.object.kind==K::gate && e.object.name==lamp.target.object.name;
    });
    require(gate!=lamp.game.entities.end(),"Missing shutter");
    const float wall=gate->x-gate->object.parameter/2;
    lamp.game.courier={wall-8,gate->object.secondary-10};
    lamp.game.step({.horizontal=1,.dash=true});
    require(lamp.game.courier.x<=wall-7,"Dash passed through a shutter");
    lamp.at();
    lamp.game.step({});
    require(gate->removed && lamp.game.saveRequested(),"Lever did not unlock and save");
    Campaign loaded(lamp.game.progress);
    require(std::ranges::any_of(loaded.entities,[&](const Entity& e){return e.object.id==gate->object.id && e.removed;}),
            "Shutter closed on reload");

    Campaign post(Snapshot{.stageId=25});
    const auto door=std::ranges::find(post.stage.objects,K::exit,&Object::kind);
    auto arrive=[&]{ post.courier={door->x,door->y}; post.step({}); };
    arrive();
    require(post.lettersLeft()==3 && post.status==Campaign::Status::playing,"Post door opened early");
    for (const auto& e : post.entities) if (e.object.kind==K::letter) {
        post.courier={e.x,e.y};
        const int left=post.lettersLeft();
        post.step({});
        require(post.lettersLeft()==left-1 && Campaign(post.progress).lettersLeft()==left-1,"Missing letter after reload");
        post.step({});
        require(post.lettersLeft()==left-1,"Letter awarded twice");
    }
    arrive();
    require(post.status==Campaign::Status::cleared,"Post door stayed shut");

    for (const auto& stage : content::stages) if (stage.bossPhase) {
        const int hearts=stage.baronHearts();
        Campaign battle(Snapshot{.stageId=stage.id, .bossHits=hearts-1});
        auto& b=battle.baron;
        require(!battle.exitReady() && b.maxHp==hearts,"Boss disappeared on reload");
        battle.courier={b.home-205,b.floor};
        int warnings = 0, attacks = 0;
        for (int i=0; i<260 && !b.vulnerable(); ++i) {
            const float previous = b.y;
            battle.step({});
            require(std::abs(b.y-previous)<=4.01f, "Boss snapped into position");
            warnings += battle.heard(Campaign::Cue::warning);
            attacks += b.state==Baron::State::attack;
        }
        require(warnings==1 && attacks==48, "Boss warning or attack duration");
        require(b.vulnerable() && battle.barrels.empty(),"No clear boss opening");
        for(int i=0;i<20;++i) battle.step({});
        battle.courier={b.x-14,b.floor};
        battle.step({.horizontal=1,.dash=true});
        require(battle.exitReady() && battle.progress.bossHits==hearts && battle.saveRequested(),"Final boss hit");
        Campaign after(battle.progress);
        require(after.exitReady() && !after.baron.active() && std::ranges::none_of(after.entities,[](const auto& e) {
            return e.object.kind==K::gate && e.object.name=="escape" && !e.removed;
        }),"Escape locked after reloading victory");
    }
    // At the red-to-gold boundary stand in the flame without dashing.
    // Only the red frame may take a heart.
    for (const int remaining : {1,2}) {
        Campaign flame(Snapshot{.stageId=9});
        for (auto& e : flame.entities) e.removed=true;
        for (int i=0;i<80;++i) flame.step({});
        auto& b=flame.baron;
        b.attack=Baron::Attack::flame;
        b.state=Baron::State::attack;
        b.timer=remaining;
        b.facing=-1;
        b.y=b.floor-21;
        flame.courier={b.x-64,b.floor};
        flame.step({});
        require(b.vulnerable()==(remaining==1) && flame.progress.hearts==(remaining==1?3:2),
                "Fire damage disagreed with the visible attack");
    }
    std::cout<<"Weather, storm coat, shutters, mail hunts and all five boss recoveries passed\n";
}

// Step off every rung in both directions, including next to low shelves.
// A clear with Up held all the way can miss a sideways collision.
void hatches() {
    int count = 0, attempts = 0;
    for (const auto& stage : content::stages) for (const auto& o : stage.objects) {
        if (o.kind != K::ladder) continue;
        ++count;
        Campaign climb(Snapshot{.stageId=stage.id});
        for (auto& e : climb.entities) e.removed = true;
        climb.courier={o.x, o.y + o.parameter};
        for (int direction : {-1,1}) {
            const float destination = direction < 0 ? o.y : o.y + o.parameter;
            for (int frame=0; frame<300 && climb.courier.y != destination; ++frame) {
                climb.step({.vertical=float(direction)});
                if (!climb.isClimbing()) continue;
                for (Input action : {Input{.horizontal=-1}, Input{.horizontal=1},
                                     Input{.jump=true,.jumpHeld=true,.vertical=-1},
                                     Input{.horizontal=-1,.dash=true}, Input{.horizontal=1,.dash=true}}) {
                    ++attempts;
                    Campaign test = climb;
                    test.step(action);
                    require(!test.isClimbing(), "Stuck on rung");
                    const auto& p = test.courier;
                    for (const auto& t : stage.terrain) {
                        if (t.plank || t.decorative || p.x+7<=t.x || p.x-7>=t.x+t.w) continue;
                        if (p.y-.01f>t.y && p.y-24+.01f<t.y+t.h)
                            throw std::runtime_error("Rung in terrain on "+std::string(stage.title)+" at "+
                                std::to_string(int(p.x))+", "+std::to_string(int(p.y)));
                    }
                }
            }
            if (climb.courier.y!=destination || !climb.courier.grounded)
                throw std::runtime_error("Broken ladder in "+std::string(stage.title)+" at "+std::to_string(int(o.x)));
        }
    }
    require(count > 600, "Missing ladders");
    std::cout<<count<<" ladders and "<<attempts<<" dismounts passed\n";
}

void landings() {
    int count = 0, posts = 0;
    for (const auto& s : content::stages) for (const auto& z : s.channels) {
        const auto bank = std::ranges::find_if(s.terrain,[&](const auto& t) {
            return !t.decorative && t.x <= z.right && t.x+t.w > z.right &&
                   t.y >= z.top + 24 && t.y <= z.bottom;
        });
        require(bank != s.terrain.end(), "Missing landing");
        ++count;
        Campaign c(Snapshot{.stageId=s.id});
        c.courier = {.x=z.right, .y=float(bank->y), .grounded=true};
        for (int tick=0; tick<20; ++tick) {
            c.step({.horizontal=-1, .dash=tick==0});
            const auto& p = c.courier;
            require(!c.channel() && p.grounded && p.x==z.right && p.y==bank->y && p.vx==0,
                    "Dashing back through a one-way landing");
        }
        c.step({.horizontal=1, .jump=true, .jumpHeld=true});
        require(c.courier.x>z.right && c.courier.y<bank->y, "Stuck on the bank");
        if (z.top > 32) {
            Campaign high(Snapshot{.stageId=s.id});
            for (auto& e : high.entities) e.removed = true;
            high.courier={z.gates.front().x-19, z.top-4, 168, 220};
            for (int i=0; i<15 && !high.channel(); ++i) high.step({.horizontal=1});
            require(high.channel()==&z && high.courier.x<=z.gates.front().x-18 &&
                    high.courier.y>=z.top+24, "Diving into the first post from above");
        }
        if (s.id==8) {
            Campaign below(Snapshot{.stageId=s.id});
            below.courier = {.x=z.right, .y=s.spawnY, .grounded=true};
            below.step({.horizontal=-1,.dash=true});
            require(below.courier.x < z.right && !below.channel(), "Wind blocking the bottom floor");
        }
        // Fire two identical shots at each post. Only the one aligned
        // with the current opening should get through.
        Campaign shots(Snapshot{.stageId=s.id});
        for (auto& e : shots.entities) e.removed = true;
        for (const auto& post : z.gates) {
            const auto gap = post.opening(z.top,z.bottom,shots.progress.ticks+1);
            const float clear = (gap.top+gap.bottom)/2;
            const float wood = gap.top-z.top > z.bottom-gap.bottom ?
                (z.top+gap.top)/2 : (z.bottom+gap.bottom)/2;
            shots.sparks = {{post.x-15,wood,120,0,0}, {post.x-15,clear,120,0,0}};
            shots.step({});
            require(shots.sparks.size()==1 && shots.sparks.front().y==clear, "Sparks ignored the wind gap");
            ++posts;
        }
    }
    require(count >= 160, "Missing currents");
    std::cout<<count<<" one-way wind landings and "<<posts<<" spark openings passed\n";
}

void fullJournal(const std::filesystem::path& path) {
    Profile player;
    auto finish=[&](int mask,int damage,int score,unsigned ticks) {
        Campaign sample;
        Snapshot run{.score=score,.ticks=ticks,.damage=damage};
        int bit=1;
        for (const auto& o : sample.stage.objects) if (o.kind==K::gem) {
            if (mask&bit) run.collected.push_back(o.id);
            bit<<=1;
        }
        Campaign clear(run);
        const auto& door=*std::ranges::find(clear.stage.objects,K::exit,&Object::kind);
        clear.courier={door.x,door.y};
        clear.step({});
        player.finish(clear);
    };
    finish(3,0,5000,7800);
    const int best=player.best(1);
    require(player.awards(1).clean && !player.awards(1).express && best>0,"Slow clean run awards");
    finish(4,1,250,1070);
    finish(0,1,0,6000);
    const auto a=player.awards(1);
    require(a.gems==7 && a.express && a.clean && a.time==1071 && player.best(1)==best,"Replay lost marks or record");

    {
        Journal writer(path);
        for (int i=0; i<3; ++i) {
            auto& p=writer.save.profiles[i];
            for (const auto& stage : content::stages) {
                p.complete(stage.id,1000000000-i);
                p.stamps[stage.id]={1800000000u+unsigned(i),7,i==0,i==1};
            }
            for (int j=0;j<12;++j) p.recordCourse(2000000+j,999999999);
            const auto& stage=content::stages[std::size(content::stages)-1-i*4];
            auto& run=p.run.emplace();
            run.stageId=stage.id;
            run.damage=17;
            run.bossHits=stage.baronHearts();
            for (const auto& o : stage.objects) {
                if (o.kind==K::checkpoint) run.checkpoint=o.id;
                if (o.kind==K::enemy) run.defeated.push_back(o.id);
                if (o.kind==K::coin || o.kind==K::gem || o.kind==K::windCrystal ||
                    o.kind==K::powerup || o.kind==K::letter || o.kind==K::lever) run.collected.push_back(o.id);
            }
        }
        writer.enqueue();
        require(writer.flush(),"Full journal commit");
        writer.save.selected=2;
        writer.enqueue();
        require(writer.flush(),"Second full journal commit");
    }
    Journal reader(path);
    require(reader.save.revision==2 && reader.save.selected==2,"Second full revision lost");
    for (int i=0;i<3;++i) {
        const auto& p=reader.save.profiles[i];
        for (int chapter=1; chapter<=int(std::size(content::chapters)); ++chapter)
            require(p.goldStamp(chapter), "Gold stamp did not survive reload");
        require(p.cleared()==240 && p.gemTotal()==720 && p.family.size()==12 && p.best(249)==1000000000-i &&
            p.awards(249).clean==(i==0) && p.awards(249).express==(i==1) && p.run && p.run->damage==17,
            "Full profile lost progress");
        Campaign loaded(*p.run);
        require(loaded.exitReady() && loaded.gemMask()==7 && !loaded.lettersLeft(),"Full replay restoration");
    }
    std::cout<<"Replays and three complete profiles with active runs passed\n";
}
}

int main(int argc,char** argv) {
    try {
        require(argc==2,"Pass a fresh verification directory");
        directions();
        movingGround();
        enemyBehavior();
        missions();
        hatches();
        landings();
        fullJournal(newVerificationDirectory(argv[1]));
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<"Encounter check failed: "<<e.what()<<'\n';
        return 1;
    }
}
