#pragma once

#include "campaign.hpp"
#include <algorithm>
#include <cmath>

namespace bw {

// Resolve the next *reachable* action on a multi-storey route. A jump or a
// wooden ledge belongs to the same storey as its solid floor. Choosing the
// floor before the ladder keeps the directions stable while walking across it.
struct TowerGuide {
    enum class Step { walk, ladder, drop };
    Step step = Step::walk;
    float x = 0;
    float floor = 0;
    bool up = false;
    int rung = 0, count = 0;
    const Object* target = nullptr;

    std::string_view direction(const Courier& p) const {
        if (step == Step::drop) return x < p.x ? "DROP LEFT" : "DROP RIGHT";
        if (step == Step::ladder && std::abs(p.x-x) <= 11) {
            if (p.grounded && p.y < floor-6) return "DROP DOWN";
            return up ? "UP" : "DOWN";
        }
        if (step == Step::walk && p.grounded && std::abs(p.x-x)<16 && p.y<floor-24) return "DROP DOWN";
        return x < p.x ? "LEFT" : "RIGHT";
    }

    std::string label(const Campaign& game) const {
        const auto& p = game.courier;
        const bool post = game.stage.route == Route::post;
        std::string result = step == Step::drop ? "" : "DOOR  ";
        if (post && game.lettersLeft()) result = "MAIL "+std::to_string(3-game.lettersLeft())+"/3  ";
        if (step == Step::ladder) {
            if (!post) result = "LADDER "+std::to_string(rung)+"/"+std::to_string(count)+"  ";
            else if (std::abs(x-p.x)>11) result += "LADDER ";
            else if (direction(p)!="DROP DOWN") result += "CLIMB ";
        }
        return result + std::string(direction(p));
    }
};

inline TowerGuide towerGuide(const Campaign& game) {
    const auto& s = game.stage;
    const auto& p = game.courier;
    const auto* current = game.currentLadder();
    TowerGuide guide;
    guide.floor = p.y;
    if (!current && s.route != Route::descent) {
        // The Furnace Ladder has metal shelves between the main decks.
        // Only ladder landings count as floors, even when a shelf is solid.
        float floor = float(s.height);
        for (const auto& o : s.objects) if (o.kind == ObjectKind::ladder) {
            for (float y : {o.y, o.y+o.parameter}) if (y >= p.y-1) floor = std::min(y,floor);
        }
        if (floor < s.height) guide.floor = floor;
    }
    const Object* goal = &*std::ranges::find(s.objects,ObjectKind::exit,&Object::kind);
    if (game.lettersLeft()) {
        const Object* letter = nullptr;
        for (const auto& e : game.entities) if (e.object.kind==ObjectKind::letter && !e.removed) {
            const float d = std::abs(e.y-guide.floor);
            if (!letter || d < std::abs(letter->y-guide.floor) ||
                (d==std::abs(letter->y-guide.floor) && e.y<letter->y)) letter = &e.object;
        }
        if (letter) goal = letter;
    }
    guide.target = goal;
    guide.x = goal->x;
    if (s.route == Route::descent) {
        const Terrain* deck = nullptr;
        for (const auto& t : s.terrain) {
            if (t.decorative || t.plank || t.y < p.y-1) continue;
            if (!deck || t.y < deck->y) deck = &t;
        }
        if (deck && deck->y < goal->y) {
            guide.step = TowerGuide::Step::drop;
            guide.x = deck->x > 0 ? 0 : float(s.width);
        }
        return guide;
    }
    if (goal->y == guide.floor) return guide;
    guide.up = goal->y < guide.floor;
    const Object* nearest = current;
    for (const auto& o : s.objects) if (o.kind == ObjectKind::ladder) {
        ++guide.count;
        if (o.y >= guide.floor) ++guide.rung;
        if (current || (guide.up ? o.y+o.parameter : o.y) != guide.floor) continue;
        if (!nearest || std::abs(o.x-p.x) < std::abs(nearest->x-p.x)) nearest = &o;
    }
    if (nearest) {
        guide.step = TowerGuide::Step::ladder;
        guide.x = nearest->x;
        ++guide.rung;
    }
    return guide;
}

}
