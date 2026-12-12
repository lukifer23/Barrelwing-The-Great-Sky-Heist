#pragma once
#include "delivery.hpp"

namespace mail
{
    // 1/256 pixel per tick. Rendering and acceptance both consume this simulation.
    struct controls { int dx, dy; bool jump, held, dash; };
    constexpr int abs_i(int a) { return a < 0 ? -a : a; }
    constexpr int limit(int a, int low, int high) { return a < low ? low : a > high ? high : a; }

    struct trail
    {
        int x=32*256, y=132*256, vx=0, vy=0, camera=0, facing=1;
        int floor=0, grip=-1, grace=6, buffer=0, flap=1, dash=0, cooldown=0;
        int safe_x=32, safe_y=132, shield=0, tick=0, falls=0;
        int nuts=0, gems=0, crushed=0, lives=3;
        unsigned taken=0;
        int climbed=0, drop=-1, recovery=0;
        bool jumped=false, pickup=false, hit=false, arrived=false, lost=false, release=false;

        void start(const plan& level)
        {
            *this = trail{};
            safe_y=level.ground[0].y;
            y=safe_y*256;
        }

        int px() const { return (x+128)/256; }
        int py() const { return (y+128)/256; }
        static int wave(int t,int extent)
        {
            int cycle=t%(extent*2);
            return cycle>extent ? extent*2-cycle : cycle;
        }
        int surface(ledge g) const { return g.lift ? g.y-wave(tick/2,g.lift) : g.y; }
        int barrel_x(patrol p) const { return p.left+wave(tick,p.right-p.left); }
        bool close(point p,int w,int h) const { return abs_i(px()-p.x)<=w && abs_i(py()-10-p.y)<=h; }
        int climbs() const { return (climbed&1)+((climbed>>1)&1)+((climbed>>2)&1); }
        bool needs_climb(const plan& level) const { return level.type==job_type::harvest && climbs()<2; }
        bool can_drop(const plan& level) const
        {
            if(floor<0) return false;
            for(int i=0;i<level.count;++i)
            {
                auto g=level.ground[i];
                if(!g.lift && g.y>py()+16 && px()>=g.x && px()<=g.x+g.tiles*32) return true;
            }
            return false;
        }
        int cargo(const plan& level) const
        {
            return level.type==job_type::harvest ? nuts : (gems&1)+((gems>>1)&1)+((gems>>2)&1);
        }
        point next(const plan& level) const
        {
            if(needs_climb(level))
            {
                point ladder{};
                for(int i=0;i<3;++i)
                {
                    point p=level.ladders[i];
                    if(climbed&(1<<i)) continue;
                    if(!ladder.x || abs_i(p.x-px())<abs_i(ladder.x-px())) ladder=p;
                }
                return ladder;
            }
            if(cargo(level)>=level.quota) return level.box;
            point target=level.box;
            int best=10000;
            for(int i=0; i<(level.type==job_type::harvest ? 24 : 3); ++i)
            {
                bool orchard=level.type==job_type::harvest;
                point p=orchard ? level.nuts[i] : level.gems[i];
                if(!p.x || ((orchard ? taken : unsigned(gems)) & (1u<<i))) continue;
                int cost=abs_i(p.x-px())+(p.x<px()-12 ? (orchard?260:0) : 0);
                if(cost<best) { best=cost; target=p; }
            }
            return target;
        }
        void damage()
        {
            if(shield) return;
            --lives;
            shield=95;
            hit=true;
            vy=-650;
            vx=-facing*240;
            grip=floor=-1;
            dash=0;
            release=true;
        }

        void step(const plan& level, controls key)
        {
            jumped=hit=pickup=lost=false;
            if(floor>=0) y-=surface(level.ground[floor])*256;
            ++tick;
            if(floor>=0) y+=surface(level.ground[floor])*256;
            if(shield) --shield;
            if(recovery) --recovery;
            if(drop>=0 && py()>surface(level.ground[drop])+6) drop=-1;
            if(cooldown) --cooldown;
            if(dash && --dash==0 && key.dx!=facing) vx=0;
            if(grace) --grace;
            if(buffer) --buffer;
            if(key.jump && key.dy>0 && can_drop(level))
            {
                drop=floor;
                floor=-1;
                grace=buffer=0;
                release=true;
                vy=256;
            }
            else if(key.jump) buffer=dash+7;
            if(!key.dy) release=false;
            if(key.dx && !dash) facing=key.dx;
            if(key.dash && !cooldown && !key.jump)
            {
                cooldown=48;
                dash=9;
                vy=0;
                grip=floor=-1;
                release=true;
            }
            if(key.dy && !release && !dash && grip<0)
            {
                for(int i=0;i<3;++i)
                {
                    point p=level.ladders[i];
                    if(p.x && abs_i(px()-p.x)<=10 && py()>=p.y && py()<=p.y+64 &&
                        (key.dy<0 ? py()>p.y : py()<p.y+64)) { grip=i; break; }
                }
            }
            if(grip>=0)
            {
                point p=level.ladders[grip];
                if(key.jump || (key.dx && !key.dy)) { grip=-1; release=true; grace=6; }
                else
                {
                    x=p.x*256;
                    vx=vy=0;
                    floor=-1;
                    flap=1;
                    y=limit(y+key.dy*344,p.y*256,(p.y+64)*256);
                    if(y==p.y*256 && key.dy<0 && !(climbed&(1<<grip)))
                    {
                        climbed|=1<<grip;
                        pickup=true;
                    }
                    if(y==p.y*256 || y==(p.y+64)*256) { grip=-1; release=true; }
                }
            }
            const int previous=y;
            if(grip<0)
            {
                if(floor>=0) { grace=6; flap=1; }
                if(!dash)
                {
                    vx+=limit(432*key.dx-vx,-80,80);
                    if(buffer && (grace || flap))
                    {
                        vy=grace ? -1030 : -882;
                        if(!grace) flap=0;
                        buffer=grace=0;
                        floor=-1;
                        jumped=true;
                    }
                    vy=limit(vy+(vy<0 && !key.held ? 86 : 40),-1200,970);
                }
                else vx=facing*886;
                x=limit(x+vx,9*256,(level.width-9)*256);
                y+=vy;
                if(y<40*256) { y=40*256; vy=0; }
                floor=-1;
                if(vy>=0)
                {
                    for(int i=0;i<level.count;++i)
                    {
                        if(i==drop) continue;
                        const ledge& g=level.ground[i];
                        int top=surface(g)*256;
                        if(px()<g.x-4 || px()>g.x+g.tiles*32+4 || previous>top+5*256 || y<top) continue;
                        y=top;
                        vy=0;
                        floor=i;
                        if(!g.lift && px()>g.x+7 && px()<g.x+g.tiles*32-7)
                        {
                            int anchor=limit(px(),g.x+27,g.x+g.tiles*32-27);
                            for(point teeth:level.spikes)
                                if(teeth.x && teeth.y==g.y && abs_i(anchor-teeth.x)<26)
                                    anchor=teeth.x+26<g.x+g.tiles*32-8 ? teeth.x+26 : teeth.x-26;
                            safe_x=anchor; safe_y=top/256;
                        }
                    }
                }
            }
            if(y>177*256)
            {
                x=safe_x*256; y=safe_y*256;
                vy=vx=dash=buffer=0;
                flap=1; grace=6;
                shield=70; recovery=40; drop=-1; ++falls; lost=true;
            }
            camera=limit(camera,px()-102,px()-84);
            camera=limit(camera,0,level.width-240);
            for(int i=0;i<24;++i)
            {
                point p=level.nuts[i];
                if(p.x && !(taken&(1u<<i)) && close(p,11,15))
                {
                    taken|=1u<<i;
                    ++nuts;
                    pickup=true;
                }
            }
            for(int i=0;i<3;++i)
            {
                point p=level.gems[i];
                const bool charging=level.type==job_type::charge;
                if(p.x && !(gems&(1<<i)) &&
                   (charging ? dash && close(p,20,20) : close(p,13,17)))
                {
                    gems|=1<<i;
                    pickup=true;
                }
                patrol b=level.barrels[i];
                if(!b.left || (crushed&(1<<i)) || !close({barrel_x(b),b.y},11,15)) continue;
                if(dash || (vy>0 && previous/256<=b.y-4))
                {
                    crushed|=1<<i;
                    if(!dash) vy=-736;
                    pickup=true;
                }
                else damage();
            }
            for(point p:level.spikes)
                if(p.x && close({p.x,p.y-4},9,12)) damage();
            // A runner who clears the postbox in midair can land just beyond it.
            arrived=lives>0 && !needs_climb(level) && cargo(level)>=level.quota && px()>=level.box.x-14 &&
                    abs_i(py()-level.box.y)<=17;
        }
    };
}
