// Prove the Clean award is possible on each delivery. Replay from spawn
// and try an earlier dodge just before the first hit. Each attempt only
// submits D-pad and button inputs, with the same release rules as the tour.
#include "route-pilot.hpp"
#include <array>
#include <iostream>

namespace {
using namespace bw;

struct Dodge {
    int start, length;
    Input input;
};
struct Result {
    bool cleared;
    int ticks, facing;
};
using Plan = std::vector<Dodge>;

Result run(const StageData& stage, const Plan& plan) {
    Campaign c(Snapshot{.stageId=stage.id});
    test::RoutePilot pilot;
    auto next = plan.begin();
    for (int i=0; i<stage.par*90 && c.status==Campaign::Status::playing; ++i) {
        Input keys;
        if (next != plan.end() && i >= next->start) {
            const Input command = i == next->start ? next->input : Input{};
            keys = pilot.next(c,&command);
            if (i+1==next->start+next->length) ++next;
        } else keys = pilot.next(c);
        c.step(keys);
        if (c.progress.damage || c.progress.deaths) return {false,i+1,c.courier.facing};
    }
    return {c.status==Campaign::Status::cleared, int(c.progress.ticks), c.courier.facing};
}

bool solve(const StageData& stage, Plan& plan, Result hit, int& tries) {
    const int limit = stage.par*90;
    if (hit.cleared) return true;
    if (hit.ticks>=limit || plan.size()>=12) return false;
    for (int lead : {4,9,17,27,42,66,92,125}) {
        const int at = hit.ticks - lead;
        if (at < 0 || (!plan.empty() && at<plan.back().start+plan.back().length)) break;
        const float dir = float(hit.facing);
        const std::array<Dodge,7> alternatives{{
            {at,1,{.horizontal=dir,.dash=true}}, {at,1,{.horizontal=dir,.jump=true}},
            {at,9,{}}, {at,25,{}}, {at,47,{}}, {at,9,{.jump=true}}, {at,1,{.horizontal=-dir,.dash=true}}
        }};
        for (const auto& dodge : alternatives) {
            if (++tries>240) return false;
            plan.push_back(dodge);
            const auto next = run(stage,plan);
            if (next.cleared || (next.ticks>hit.ticks+65 && solve(stage,plan,next,tries))) return true;
            plan.pop_back();
        }
    }
    return false;
}
}

int main() {
    int clears=0;
    for (const auto& stage : content::stages) {
        int tries = 0;
        Plan plan;
        if (solve(stage,plan,run(stage,plan),tries)) ++clears;
        else std::cerr<<"No clean run found for "<<stage.title<<'\n';
    }
    std::cout<<clears<<"/"<<std::size(content::stages)<<" no-damage finishes\n";
    return clears==int(std::size(content::stages)) ? 0 : 1;
}
