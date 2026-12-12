#pragma once
#include "campaign.hpp"
#include <algorithm>
#include <cmath>

namespace bw {
struct Opening {
    float x, top, bottom;
    bool blocked(const Courier& p) const {
        // 22px gate, 14x24 courier with feet at p.y.
        return std::abs(p.x-x)<18 && (p.y-24<top || p.y>bottom);
    }
};
struct FlightGate {
    float x, center, size, amplitude, speed, phase;
    Opening opening(float ceiling,float floor,unsigned tick) const {
        float y=center;
        if (amplitude) y=std::clamp(y+std::sin(tick/60.f*speed+phase)*amplitude,
                                   ceiling+size/2+4,floor-size/2-4);
        return {x,y-size/2,y+size/2};
    }
};
struct Channel {
    float left,top,right,bottom;
    std::span<const FlightGate> gates;
};
struct FlightMotion {
    float speed,gravity,impulse,maxRise;
    int cooldownMs;
    bool step(const Channel& zone,Courier& p,int& cooldown,bool jump) const {
        if (cooldown>0) --cooldown;
        const bool flap=jump && !cooldown;
        if (flap) {
            p.vy=std::max(maxRise,p.vy+impulse);
            cooldown=cooldownMs*60/1000+1;
        }
        p.grounded=false;
        p.vx=speed;
        p.vy+=gravity/60;
        p.x+=p.vx/60;
        p.y+=p.vy/60;
        if(p.y<zone.top+24) { p.y=zone.top+24; p.vy=std::max(0.f,p.vy); }
        if(p.y>zone.bottom-4) { p.y=zone.bottom-4; p.vy=std::min(0.f,p.vy); }
        return flap;
    }
};
}
