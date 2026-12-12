#pragma once
#include "../gba/include/challenge.hpp"
#include "../gba/include/course.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace bw {
// Ruleset 5. Keep the cartridge's 20.12 units and 60 Hz tick rounding.
struct Sprint {
    static constexpr int unit=4096;
    struct Gate {
        barrelwing::course_gate spec;
        bool passed=false, hit=false;
        bool taken[3]{};
    };
    barrelwing::course course;
    std::vector<Gate> gates;
    uint32_t seed;
    int category;
    bool practice, family;
    int hearts, passes=0, coins=0, score=0, blocked=0;
    int tick=0, y=132*unit, velocity=0, shield=0, last=-1000, buffer=0;
    int64_t distance=0;
    bool armed=false, flapped=false, hurt=false, picked=false;

    Sprint(uint32_t value,int cls,bool training=false,bool challenge=false)
        : course(value), seed(value), category(cls), practice(training), family(challenge), hearts(cls?1:3) {
        gates.reserve(8);
        spawn();
    }
    int elapsed() const { return int(int64_t(tick)*1000/60); }
    int speed() const { return std::min(category?215:195,(category?145:110)+elapsed()/900); }
    int relative(int x) const { return int(int64_t(x)*unit-distance); }
    static int rounded(int64_t raw) { return int((raw+unit/2)/unit); }
    bool spikes(const Gate& g) const { return !practice && g.spec.index%3==1; }
    std::string code() const {
        std::string result="BW1-000000";
        barrelwing::encode_challenge(seed,category,result.data()+4);
        return result;
    }
    void spawn() {
        while(relative(course.next_x())<=580*unit)
            gates.push_back({course.next(speed(),elapsed(),practice?124:category?72:96,practice?124:category?86:112)});
    }
    void step(bool tap,bool held) {
        if(!hearts) return;
        const int before=elapsed();
        int travel=(practice?55:category?speed():std::min(speed(),62+before/150))*unit/60;
        ++tick;
        velocity=std::min(280*unit,velocity+620*(unit/60));
        if(!held) armed=false;
        if(tap) { armed=true; buffer=5; }
        const int since=elapsed()-last;
        flapped=(buffer && since>=150) || (armed && since>=250);
        if(flapped) { velocity=-250*unit; last=elapsed(); buffer=0; }
        if(buffer) --buffer;
        y+=velocity*(unit/60)/unit;
        if(y<80*unit || y>236*unit) { y=std::clamp(y,80*unit,236*unit); velocity=0; }
        shield=std::max(0,shield-(elapsed()-before));
        blocked=0;
        hurt=picked=false;
        for(const auto& g:gates) {
            const int x=relative(g.spec.x);
            if(x<=88*unit || x-travel>=136*unit) continue;
            const int top=(g.spec.gap_y-g.spec.gap_h/2+21)*unit;
            const int bottom=(g.spec.gap_y+g.spec.gap_h/2+3)*unit;
            if(y<top || y>bottom) {
                if(x>=136*unit) { travel=x-136*unit; blocked=y>bottom?1:-1; }
                else { y=std::clamp(y,top,bottom); velocity=0; }
            }
            break;
        }
        distance+=travel;
        for(auto& g:gates) {
            if(spikes(g) && !g.hit && y>219*unit && std::abs(relative(g.spec.x+96)-112*unit)<23*unit) {
                g.hit=true;
                if(!shield) { --hearts; shield=1200; hurt=true; }
            }
        }
        for(auto& g:gates) {
            if(!hearts) break;
            const int x=relative(g.spec.x);
            if(!g.passed && x<=88*unit) { ++passes; g.passed=true; }
            if(!g.spec.has_acorns) continue;
            for(int j=0;j<3;++j) {
                int ax=rounded(x)-(30+j*22), dy=g.spec.acorn_y[j]-rounded(y);
                if(!g.taken[j] && ax>100 && ax<124 && dy> -26 && dy<2) {
                    ++coins; g.taken[j]=true; picked=true;
                }
            }
        }
        score=rounded(distance)/6+coins*25;
        std::erase_if(gates,[&](const Gate& g){return relative(g.spec.x)<=-120*unit;});
        if(hearts) spawn();
    }
};
}
