#pragma once
#include "acorn_trail.hpp"
#include <algorithm>
#include <cmath>

// This driver only returns controller inputs. It must not change physics,
// award pickups, move Pip, suppress hazards or write to a player profile.
namespace bw::test {
struct RoutePilot {
    int tick = 0, jump = -100, held = 0;
    int stuck = 0;
    float lastX = -1;
    bool wasHeld = false, wasDashing = false;
    bool goingBack = false;

    static float aim(float dx, float speed) {
        return std::abs(dx - speed * .045f) <= 4 ? 0 : std::copysign(1.f, dx - speed * .045f);
    }
    static const Object& door(const Campaign& c) {
        return *std::ranges::find(c.stage.objects, ObjectKind::exit, &Object::kind);
    }
    static bool threat(const Campaign& c, float reach, bool iron = false) {
        const auto& p = c.courier;
        for (const auto& barrel : c.barrels)
            if ((barrel.variant == "armored") == iron && std::abs(p.x - barrel.x) < reach && std::abs(p.y - 9 - barrel.y) < 21) return true;
        if (iron) return false;
        for (const auto& e : c.entities) {
            if (e.removed || e.object.kind != ObjectKind::enemy) continue;
            if (std::abs(p.x - e.x) < reach && std::abs(p.y - e.y) < 32) return true;
        }
        return false;
    }

    Input fly(const Campaign& c) const {
        const auto& z = *c.channel();
        const auto& p = c.courier;
        float target = z.bottom - 27;
        for (const auto& gate : z.gates) {
            if (gate.x + 18 < p.x) continue;
            const auto gap = gate.opening(z.top, z.bottom, c.progress.ticks + 1);
            target = (gap.top + gap.bottom) / 2 + 12;
            break;
        }
        return {1, p.y + p.vy * .17f > target + 5 && tick - jump >= 10, false, c.dashReady() && threat(c, 31)};
    }

    Input bridge(const Campaign& c) {
        const auto& p = c.courier;
        const auto& exit = door(c);
        const bool post = c.stage.route == Route::post;
        if (post && !c.isClimbing() && (tick == 1 || p.grounded) &&
            std::ranges::any_of(c.stage.terrain,[&](const auto& t) { return !t.plank && t.y == p.y; })) {
            goingBack = std::ranges::any_of(c.entities,[&](const auto& e) {
                return !e.removed && e.object.kind == ObjectKind::letter && e.y > p.y + 1;
            });
        }
        const bool back = post && (!c.lettersLeft() || goingBack);
        const Object* ladder = nullptr;
        for (const auto& o : c.stage.objects) {
            if (o.kind != ObjectKind::ladder) continue;
            if (back) {
                // A jump over an iron barrel stays on the same deck.
                // Never steer back up to the ladder we just descended.
                if (o.y + o.parameter <= p.y + (c.isClimbing() ? 1 : 105)) continue;
                if (!ladder || o.y < ladder->y || (o.y == ladder->y && std::abs(p.x - o.x) < std::abs(p.x - ladder->x))) ladder = &o;
            } else {
                if (o.y >= p.y - 1) continue;
                if (!ladder || o.y > ladder->y) ladder = &o;
            }
        }
        float x = ladder ? ladder->x : exit.x;
        const float base = ladder ? ladder->y + (back ? 0 : ladder->parameter) : exit.y;
        if (post && !back && !c.isClimbing()) {
            for (const auto& e : c.entities) if (e.object.kind == ObjectKind::letter && !e.removed &&
                std::abs(e.y - base) < 2) { x = e.x; ladder = nullptr; break; }
        }
        const float dx = x - p.x;
        if (c.isClimbing() || (ladder && std::abs(dx) < 10 && p.y >= ladder->y && p.y <= ladder->y + ladder->parameter + 4))
            return {0, false, false, false, back ? 1.f : -1.f};
        const float direction = aim(dx, p.vx);
        const bool jumpGap = p.grounded && std::abs(dx) > 19 && !support(c, p.x + direction * 27, p.y);
        const bool flap = !p.grounded && p.flaps > 0 && std::abs(dx) > 25 && p.vy > 36 && p.y > base - 35;
        const bool hop = jumpGap || flap || (p.grounded && threat(c, 43, true));
        return {direction, hop && tick - jump > 17, false, !hop && std::abs(dx) > 58 && c.dashReady() && threat(c, 34)};
    }

    static bool support(const Campaign& c, float x, float y) {
        for (const auto& t : c.stage.terrain)
            if (!t.decorative && x >= t.x && x < t.x + t.w && t.y >= y - 3 && t.y <= y + 8) return true;
        return false;
    }

    Input descend(const Campaign& c) const {
        const auto& p = c.courier;
        float target = door(c).x, floor = door(c).y;
        for (const auto& t : c.stage.terrain) {
            if (t.plank || t.y < p.y - 1 || t.y >= floor) continue;
            floor = t.y;
            target = t.x == 0 ? c.stage.width - 25.f : 25.f;
        }
        bool hop = p.grounded && threat(c, 45, true);
        return {aim(target - p.x, p.vx), hop, false, !hop && c.dashReady() && threat(c, 34)};
    }

    Input fight(const Campaign& c) const {
        const auto& b = c.baron;
        const auto& p = c.courier;
        const float dx = b.x - p.x;
        if (b.vulnerable()) {
            bool go = std::abs(dx) < 65 && p.y - b.y < 35 && p.y - b.y > -38 && c.dashReady();
            return {go ? std::copysign(1.f, dx) : aim(dx, p.vx), !go && !c.dashReady() && p.grounded, false, go};
        }
        const bool danger = b.state == Baron::State::warning && b.timer < 9;
        if (b.attack != Baron::Attack::sweep && (b.state == Baron::State::warning || b.state == Baron::State::attack))
            return {aim(b.home - b.facing*62 - p.x, p.vx)};
        return {aim(b.home - 63 - p.x, p.vx), danger && p.grounded};
    }

    Input run(const Campaign& c) const {
        const auto& p = c.courier;
        float x = door(c).x, y = door(c).y;
        if (p.y < y - 15 && x + 18 < c.stage.width) x += 8;
        bool ladder = false, lever = false;
        for (const auto& e : c.entities) {
            if (e.object.kind == ObjectKind::lever && !e.removed && e.x < x) {
                // Optional upper shortcuts can be solid from below.
                if (std::ranges::none_of(c.entities, [&](const Entity& gate) {
                    return gate.object.kind == ObjectKind::gate && gate.object.name == e.object.name &&
                        gate.x > p.x && gate.y + gate.object.secondary >= p.y - 24;
                })) continue;
                x = e.x; y = e.y; lever = true;
            }
        }
        if (lever && (p.y - y > 40 || c.isClimbing())) {
            for (const auto& o : c.stage.objects)
                if (o.kind == ObjectKind::ladder && std::abs(o.y - y) < 1 && std::abs(o.x - x) < 50) {
                    x = o.x; ladder = true; break;
                }
        }
        const auto dx = x - p.x;
        if (c.isClimbing() || (ladder && std::abs(dx) < 9)) return {0, false, false, false, -1};
        const float dir = aim(dx, p.vx);
        const bool close = std::abs(dx) < 42;
        const float ahead = p.x + 30 * dir;
        bool gap = !support(c, ahead, p.y);
        for (const auto& t : c.stage.terrain) if (!t.decorative && !t.plank && ahead >= t.x - 48 && ahead < t.x + t.w &&
            t.y > p.y && t.y <= p.y + 115 && t.x + t.w - ahead > 54) gap = false;
        for (const auto& t : c.stage.terrain) if (!t.decorative && !t.plank && ahead >= t.x && ahead < t.x + t.w &&
            t.y > p.y && t.y <= p.y + 20) gap = false;
        for (const auto& zone : c.stage.channels)
            if (zone.left > p.x && zone.left < p.x + 40 && p.y <= zone.bottom + 10) gap = false;
        bool obstacle = false;
        for (const auto& e : c.entities) if (e.object.kind == ObjectKind::spikes && e.x > p.x &&
            e.x - p.x < 38 + e.object.parameter / 2 && std::abs(e.y - p.y) < 18) obstacle = true;
        const bool tryUp = p.y > y + 9 && std::abs(dx) < 60 && !ladder;
        const bool jumpNow = p.grounded && (tryUp || (!close && (stuck > 7 || gap || obstacle || threat(c, 44, true))));
        const bool nearingBank = std::ranges::any_of(c.stage.terrain, [&](const auto& t) {
            return !t.decorative && !t.plank && p.x + 67 >= t.x && p.x + 67 < t.x + t.w &&
                t.y > p.y && t.y - p.y < 155;
        });
        const bool flap = !p.grounded && p.flaps > 0 && p.vy > 30 &&
            (tryUp || (!close && !nearingBank));
        const bool leap = tick - jump > 15 && (jumpNow || flap);
        const bool safeDash = p.grounded || p.vy < 0 || support(c,p.x+145,p.y+24);
        const bool dash = safeDash && !leap && std::abs(dx) > 110 && c.dashReady() && threat(c, 43);
        const bool drop = close && p.y < y - 15 && p.grounded;
        return {dir, leap, false, dash, drop ? 1.f : 0.f};
    }

    Input next(const Campaign& c, const Input* steering = nullptr) {
        ++tick;
        stuck = std::abs(lastX - c.courier.x) < .01f ? stuck + 1 : 0;
        lastX = c.courier.x;
        Input k;
        if (steering) k = *steering;
        else if (c.channel()) k = fly(c);
        else if (c.baron.active()) k = fight(c);
        else if (c.stage.route == Route::climb || c.stage.route == Route::post) k = bridge(c);
        else if (c.stage.route == Route::descent) k = descend(c);
        else k = run(c);
        // A held button has to be released for at least one tick before
        // the next tap. Match the Tekko edge detector.
        if (wasHeld) k.jump = false;
        if (wasDashing) k.dash = false;
        if (k.jump) {
            jump = tick;
            held = c.channel() ? 0 : 17;
        }
        k.jumpHeld = k.jump || held > 0;
        wasHeld = k.jumpHeld;
        wasDashing = k.dash;
        if (held > 0) --held;
        return k;
    }
};
}
