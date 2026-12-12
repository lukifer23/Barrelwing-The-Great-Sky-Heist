// Exercise the exact header used by the cartridge, including missed objectives.
#include <initializer_list>
#include "trail.hpp"
#include <cstdio>
#include <cstdlib>

using namespace mail;

void check(bool ok, const char* reason)
{
    if(!ok) { std::fprintf(stderr,"%s\n",reason); std::exit(1); }
}

int main()
{
    for(const plan& level:routes)
    {
        trail p;
        p.start(level);
        p.x=level.box.x*256;
        p.y=level.box.y*256;
        p.floor=-1;
        p.step(level,{});
        check(!p.arrived && p.next(level).x < level.box.x, "Missing cargo did not send Pip back");
        for(int i=0;i<30;++i) p.step(level,{-1});
        check(p.px()<level.box.x-35 && !p.arrived,"Unable to backtrack");
        for(int cadence: {0,1,40})
        {
            p.start(level);
            for(int i=0;i<1800 && p.lives;++i)
            {
                const bool press=cadence && i%cadence==0;
                p.step(level,{1,0,press && (cadence!=1 || i==0),press,false});
                check(!p.arrived,"Blind fixed cadence completed a delivery");
                check(p.camera>=0 && p.camera<=level.width-240,"Camera escaped route");
            }
        }
    }
    trail p;
    p.start(routes[1]);
    p.x=119*256;
    for(int i=0;i<20;++i) p.step(routes[1],{0,-1});
    check(p.grip==0,"Ladder grip failed");
    p.step(routes[1],{0,-1,true,true});
    p.step(routes[1],{0,-1,false,true});
    check(p.grip==-1 && p.vy<0,"Ladder cancelled jump");
    p.start(routes[2]);
    p.x=88*256;
    for(int i=0;i<28;++i) p.step(routes[2],{});
    check(p.lives==2,"Spike contact bypassed protection");
    p.start(routes[2]);
    p.x=681*256; p.y=124*256; p.floor=4;
    p.step(routes[2],{1,0,false,false,true});
    check(p.crushed==1 && p.lives==3,"Dash did not break barrel");
    p.start(routes[0]);
    p.x=191*256;
    for(int i=0;i<6;++i) p.step(routes[0],{1});
    check(p.floor==-1,"Expected to leave edge");
    p.step(routes[0],{1,0,true,true});
    check(p.vy<0 && p.flap==1,"Edge jump consumed air flap");
    puts("Delivery controls, missing cargo, blind inputs, camera, ladder, spike and barrel checks passed");
}
