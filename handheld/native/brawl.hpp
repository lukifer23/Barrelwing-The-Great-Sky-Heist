#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace bw {
struct BrawlSetup {
    int player=0, cpu=1, arena=0, difficulty=1, race=0;
    bool valid() const {
        return player>=0 && player<5 && cpu>=0 && cpu<5 && arena>=0 && arena<3 &&
               difficulty>=0 && difficulty<3 && (race==0 || race==1);
    }
};

// Positions are feet in logical pixels, velocities are pixels per 60 Hz tick.
struct Brawl {
    struct Fighter {
        float x=0, y=264, vx=0, vy=0;
        int face=1, damage=0, stocks=3, kos=0, jumps=2;
        int stun=0, shield=0, guard=0, dash=0, cooldown=0, windup=0, swing=0, aim=0;
        bool grounded=true, lift=true, kick=true;
    };
    struct Action { float move=0; int aim=0; bool jump=false, dash=false, hit=false; };
    struct Platform { int left, right, y; };
    static constexpr Platform stages[3][4]={
        {{60,420,264},{86,186,194},{294,394,194},{193,287,133}},
        {{81,399,264},{30,113,218},{367,450,218},{157,323,174}},
        {{93,387,264},{45,155,174},{318,435,210},{181,289,119}}
    };
    struct CourierSpec { const char *name,*sprite,*move; int damage,recharge; float speed,weight; };
    static constexpr CourierSpec roster[]={
        {"PIP","pip","TAIL SWEEP",10,30,3,1}, {"FENN","fenn","EXPRESS LUNGE",8,24,3.6f,.88f},
        {"MALLOW","mallow","PARCEL SLAM",13,42,2.6f,1.18f}, {"REED","reed","SKIPPING KICK",8,26,3.2f,1},
        {"CLOVER","clover","VAULT KICK",9,29,3,1}
    };
    BrawlSetup setup;
    Fighter fighters[2];
    int ticks=0, countdown=90, winner=-1;
    bool sudden=false, struck=false, parried=false;
    Action ai;
    int jumpBuffer=0, dashBuffer=0, hitBuffer=0, dashAim=0, hitAim=0;
    explicit Brawl(BrawlSetup options): setup(options) { spawn(0); spawn(1); }
    int remaining() const { return std::max(0,(setup.race?5400:10800)-ticks); }
    int pick(int i) const { return i?setup.cpu:setup.player; }
    void spawn(int i) {
        auto& f=fighters[i];
        int stocks=f.stocks, kos=f.kos;
        f={};
        if(!i) jumpBuffer=dashBuffer=hitBuffer=0;
        f.x=i?322:158;
        f.face=i?-1:1;
        f.kos=kos;
        f.stocks=sudden?1:stocks;
        f.damage=sudden?300:0;
        f.shield=ticks && !sudden?90:0;
    }
    Action opponent() {
        auto& f=fighters[1];
        const auto& p=fighters[0];
        const auto& base=stages[setup.arena][0];
        float dx=p.x-f.x, dy=p.y-f.y;
        bool outside=f.x<base.left || f.x>base.right;
        ai.jump=ai.dash=false;
        if(outside) {
            ai.move=f.x<240?1:-1;
            ai.jump=f.y>244 && f.vy>0 && f.jumps;
            ai.dash=f.y>255 && !f.jumps && f.vy>0;
            ai.aim=-1;
            ai.hit=false;
        } else if(ticks%(18-7*setup.difficulty)==0) {
            ai.move=std::abs(dx)>30 ? (dx>0?1:-1) : 0;
            if(f.x+ai.move*16<base.left || f.x+ai.move*16>base.right) ai.move=0;
            ai.jump=(dy<-38 && f.vy>=0 && f.y>130) || (dy>45 && f.grounded && f.y<264);
            ai.aim=dy<-28?-1:dy>28?1:0;
            ai.hit=std::abs(dx)<54 && std::abs(dy)<53 && !p.shield;
            if(setup.difficulty==2 && p.windup && ai.hit && !f.dash) {
                ai.dash=true;
                ai.aim=1;
            }
        }
        return ai;
    }
    void move(int i,Action a) {
        auto& f=fighters[i];
        const auto& spec=roster[pick(i)];
        for(auto timer:{&f.stun,&f.shield,&f.guard,&f.dash,&f.cooldown,&f.swing})
            if(*timer) --*timer;
        if(!f.stun) {
            if(!f.windup && !f.swing) {
                if(a.move) f.face=a.move>0?1:-1;
                else if(a.hit) f.face=fighters[1-i].x>=f.x?1:-1;
            }
            f.vx+=(a.move*spec.speed-f.vx)*.32f;
            if(a.jump && a.aim>0 && f.grounded && f.y<264) {
                f.y+=1;
                f.vy=1;
            } else if(a.jump && (f.grounded || f.jumps)) {
                if(!f.grounded) --f.jumps;
                f.vy=f.grounded && pick(i)==4?-10:-8.6f;
            }
            if(a.dash && !f.dash && !f.windup && (a.aim!=-1 || f.lift)) {
                f.dash=pick(i)==4?69:54;
                if(a.aim>0) f.guard=14;
                else if(a.aim<0) { f.vy=-11; f.lift=false; }
                else f.vx=f.face*15;
            }
            if(a.hit && !f.cooldown && !f.guard && !f.windup) {
                f.aim=a.aim;
                f.windup=i?12:4;
                f.cooldown=spec.recharge+(i?10*(2-setup.difficulty):0);
                f.shield=0;
            } else if(f.windup && !--f.windup) {
                f.swing=8;
                if(pick(i)==1 && !f.aim) f.vx+=f.face*10;
            }
        } else f.vx*=.98f;
        if(setup.arena==1 && f.grounded && f.y==174) f.x+=ticks/180%2?1:-1;
        if(setup.arena==2 && !f.grounded) f.x+=ticks/240%2?.45f:-.45f;
        f.x+=f.vx;
        float old=f.y;
        f.vy=std::min(12.f,f.vy+.36f);
        f.y+=f.vy;
        f.grounded=false;
        for(auto ledge:stages[setup.arena]) {
            if(f.x>=ledge.left && f.x<=ledge.right && old<=ledge.y && f.y>=ledge.y) {
                f.y=ledge.y; f.vy=0; f.grounded=f.lift=f.kick=true; f.jumps=2;
            }
        }
    }
    bool connects(int i) const {
        const auto &a=fighters[i], &b=fighters[1-i];
        float dx=(b.x-a.x)*a.face, dy=b.y-a.y;
        if(!a.swing || b.shield) return false;
        return a.aim ? std::abs(dx)<34 && dy*a.aim>=-12 && dy*a.aim<61 :
            dx>=-12 && dx<(pick(i)==0?59:48) && std::abs(dy)<34;
    }
    void strike(int i) {
        auto &a=fighters[i], &b=fighters[1-i];
        a.swing=0;
        if(b.guard) {
            b.guard=b.cooldown=0; a.vx=0; a.stun=20; parried=true;
            return;
        }
        struck=true;
        b.damage=std::min(999,b.damage+roster[pick(i)].damage);
        float force=(4+b.damage*.087f+(pick(i)==2?1:0))/roster[pick(1-i)].weight;
        b.stun=std::min(26,10+b.damage/8);
        b.windup=b.swing=0;
        b.vx=a.face*force*(a.aim?.48f:1.f);
        b.vy=force*(a.aim?a.aim*1.14f:-.64f);
        if(!a.grounded && pick(i)==3 && !a.aim && a.kick && a.jumps<2) { ++a.jumps; a.kick=false; }
        if(!a.grounded && pick(i)==4 && a.aim>0) a.vy=-8;
    }
    void step(Action input) {
        struck=parried=false;
        if(winner>=0) return;
        if(countdown) { --countdown; return; }
        Action cpu=opponent();
        ++ticks;
        // Hold short taps for up to five ticks through landing and recovery.
        auto& player=fighters[0];
        if(input.jump) jumpBuffer=5;
        if(input.dash) { dashBuffer=5; dashAim=input.aim; }
        if(input.hit) { hitBuffer=5; hitAim=input.aim; }
        input.jump=jumpBuffer && player.stun<=1 && (player.grounded || player.jumps);
        input.dash=dashBuffer && player.stun<=1 && player.dash<=1 && !player.windup && (dashAim!=-1 || player.lift);
        input.hit=hitBuffer && player.stun<=1 && player.cooldown<=1 && player.guard<=1 && !input.dash;
        if(input.dash) input.aim=dashAim;
        else if(input.hit) input.aim=hitAim;
        jumpBuffer=input.jump?0:std::max(0,jumpBuffer-1);
        dashBuffer=input.dash?0:std::max(0,dashBuffer-1);
        hitBuffer=input.hit?0:std::max(0,hitBuffer-1);
        move(0,input); move(1,cpu);
        bool first=connects(0),second=connects(1);
        if(first) strike(0);
        if(second) strike(1);
        bool out[2]{};
        for(int i:{0,1}) {
            auto& f=fighters[i];
            out[i]=f.x<-20 || f.x>500 || f.y<-25 || f.y>350;
            if(out[i]) {
                ++fighters[1-i].kos;
                if(!setup.race || sudden) --f.stocks;
            }
        }
        auto &a=fighters[0], &b=fighters[1];
        if(!a.stocks || !b.stocks || (!sudden && !remaining())) {
            int lead=setup.race && !sudden?a.kos-b.kos:a.stocks-b.stocks;
            if(!lead && !setup.race && a.stocks) lead=b.damage-a.damage;
            if(lead) winner=lead>0?0:1;
            else { sudden=true; countdown=75; spawn(0); spawn(1); ai={}; }
        } else for(int i:{0,1}) if(out[i]) spawn(i);
    }
};
}
