#pragma once
#include "campaign.hpp"
#include "flight.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace bw::test {
struct Pilot {
    int heldFrames = 0;
    int lastJump = -100;
    int lastDash = -100;
    float previousX = 0;
    bool addedFlap = false;

    Input next(const Campaign& game, int frame, bool stopAtFlag = false) {
        const auto& p = game.courier;
        const auto& target = *std::find_if(game.entities.begin(), game.entities.end(), [&](const Entity& e) {
            return e.object.kind == (stopAtFlag ? ObjectKind::checkpoint : ObjectKind::exit);
        });
        const float difference = target.x - p.x;
        const float direction = difference < 0 ? -1 : 1;
        const bool nearTarget = std::abs(difference) < 46;
        const auto support = [&](float x) {
            return std::any_of(game.stage.terrain.begin(), game.stage.terrain.end(), [&](const Terrain& t) {
                return !t.decorative && x >= t.x && x < t.x + t.w && std::abs(p.y - t.y) < 4;
            });
        };
        const auto step = std::any_of(game.stage.terrain.begin(), game.stage.terrain.end(), [&](const Terrain& t) {
            return !t.decorative && !t.plank && t.x >= p.x && t.x < p.x + 30 && p.y > t.y && p.y - 24 < t.y + t.h;
        });
        const bool gap = p.grounded && support(p.x) && !support(p.x + 30 * direction);
        const bool stuck = p.grounded && std::abs(p.x - previousX) < 0.3f;
        const bool enemy = std::any_of(game.entities.begin(), game.entities.end(), [&](const Entity& entity) {
            return !entity.removed && entity.object.kind == ObjectKind::enemy && std::abs(entity.y - p.y) < 24
                && entity.x > p.x && entity.x < p.x + 60;
        });
        const bool safeLanding = std::any_of(game.stage.terrain.begin(), game.stage.terrain.end(), [&](const Terrain& t) {
            const float x = p.x + 50 * direction;
            return !t.decorative && x >= t.x && x < t.x + t.w && p.y <= t.y + 4 && t.y - p.y < 150;
        });
        const bool jump = !nearTarget && frame - lastJump > 19 && (p.grounded ? gap || step || stuck :
            p.vy > 45 && p.flaps > 0 && (!addedFlap || !safeLanding));
        const bool dash = !nearTarget && frame - lastDash > 60 && game.dashReady() && (enemy || (!p.grounded && p.vy > -80 && !safeLanding));
        if (jump) {
            lastJump = frame; heldFrames = 18;
            if (!p.grounded) addedFlap = true;
        }
        if (dash) lastDash = frame;
        previousX = p.x;
        return {std::abs(difference) > 6 ? direction : 0, jump, heldFrames-- > 0, dash};
    }
};

inline void report(std::string_view label, const Campaign& game) {
    const auto& r = game.progress;
    std::cout << label << " tick " << r.ticks << ", x " << game.courier.x << ", y " << game.courier.y
              << ", coins " << r.coins << ", lives " << r.lives << ", score " << r.score << '\n';
}

template<class Step>
void pilotBridge(const Campaign& bridge, Step step) {
    std::vector<const Object*> ladders;
    for (const auto& object : bridge.stage.objects) if (object.kind == ObjectKind::ladder) ladders.push_back(&object);
    const auto goal = std::find_if(bridge.stage.objects.begin(), bridge.stage.objects.end(), [](const auto& o) { return o.kind == ObjectKind::exit; });
    int current = 0, climbed = 0, lastJump = -100, lives = bridge.progress.lives;
    std::size_t peakBarrels = 0;
    for (int frame = 0; frame < 6800 && bridge.status == Campaign::Status::playing; ++frame) {
        const auto& p = bridge.courier;
        if (current < int(ladders.size()) && !bridge.isClimbing() && p.y <= ladders[current]->y + 2) {
            ++current;
            if (current > climbed) { climbed = current; report("Climbed a new ladder", bridge); }
        }
        if (current > 0 && p.y > ladders[current - 1]->y + 50) --current;
        const auto* target = current < int(ladders.size()) ? ladders[current] : &*goal;
        const float dx = target->x - p.x;
        const float direction = std::copysign(1.0f, dx);
        const bool close = std::abs(dx) < 10;
        const bool onLadder = bridge.isClimbing();
        const float edge = p.x + direction * 27;
        const bool groundAhead = std::any_of(bridge.stage.terrain.begin(), bridge.stage.terrain.end(), [&](const Terrain& terrain) {
            return edge >= terrain.x && edge < terrain.x + terrain.w && p.y - 5 < terrain.y && terrain.y < p.y + 35;
        });
        const bool jump = frame - lastJump > 21 && !onLadder && current < int(ladders.size()) &&
            (p.grounded ? (!groundAhead && !close) || p.y > target->y + target->parameter + 5 : p.vy > 55 && p.flaps > 0 && !close && p.y > target->y + 39);
        if (jump) lastJump = frame;
        const bool incoming = std::any_of(bridge.barrels.begin(), bridge.barrels.end(), [&](const auto& barrel) {
            return std::abs(barrel.y - (p.y - 11)) < 13 && std::abs(barrel.x - p.x) < 38;
        });
        const bool dash = !jump && !onLadder && !close && bridge.dashReady() && (incoming || (!p.grounded && p.vy > -10 && !groundAhead));
        if (lives != bridge.progress.lives) { lives = bridge.progress.lives; report("Barrel Bridge lost a life", bridge); }
        step(Input{close || onLadder ? 0 : direction, jump, frame - lastJump < 19, dash,
            (close || onLadder) && current < int(ladders.size()) ? -1.0f : 0.0f});
        peakBarrels = std::max(peakBarrels, bridge.barrels.size());
    }
    std::cout << "Barrel Bridge climbed " << climbed << " of " << ladders.size() << " ladders, peak barrels " << peakBarrels
              << ", x " << bridge.courier.x << ", y " << bridge.courier.y << ", lives " << bridge.progress.lives << '\n';
    if (bridge.status != Campaign::Status::cleared || climbed != int(ladders.size()) || !peakBarrels) throw std::runtime_error( "Barrel Bridge ordinary-input route did not clear");
}

template<class Step>
void pilotDrift(const Campaign& c, Step step, bool checkpoint=false) {
    int last=-100, zones=0, waits=0;
    const Channel* prior=nullptr;
    const bool resumed=c.progress.checkpoint;
    for(int frame=0;frame<2400 && c.status==Campaign::Status::playing;++frame) {
        if(checkpoint && c.progress.checkpoint) break;
        const auto& p=c.courier;
        const auto zone=c.channel();
        if(zone && zone!=prior) ++zones;
        prior=zone;
        Input k{.horizontal=1};
        if(zone) {
            float target=231;
            for(const auto& gate:zone->gates) if(gate.x+18>p.x) {
                auto gap=gate.opening(zone->top,zone->bottom,c.progress.ticks+1);
                target=(gap.top+gap.bottom)/2+12;
                break;
            }
            waits+=c.waitingAtGate();
            k.jump=p.y+p.vy*.17f>target+5 && frame-last>=10;
        } else {
            k.jump=p.grounded && ((p.x>448 && p.x<490) || (p.x>1522 && p.x<1570));
            k.jumpHeld=frame-last<17 || k.jump;
        }
        if(k.jump) last=frame;
        for(const auto& e:c.entities) if(e.object.kind==ObjectKind::enemy && !e.removed &&
            std::abs(e.x-p.x)<31 && std::abs(e.y-p.y)<40 && c.dashReady()) k.dash=true;
        step(k);
    }
    report("Cloudvine Drift",c);
    std::cout<<"Channels "<<zones<<", gate wait ticks "<<waits<<'\n';
    if(zones!=(resumed||checkpoint ? 1:2) || (checkpoint ? !c.progress.checkpoint : c.status!=Campaign::Status::cleared))
        throw std::runtime_error("Cloudvine route did not finish");
}

inline void driftTreasures(Campaign& game) {
    // Let the second pair of moving gates rise before leaving the bank.
    for (int i=0; i<210; ++i) game.step({});
    pilotDrift(game,[&](Input input) { game.step(input); });
}
}
