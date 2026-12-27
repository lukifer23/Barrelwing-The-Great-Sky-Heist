// Campaign actors use the same fixed-step clock, collision helpers and
// respawn boundary as movement. The renderer reads these positions directly.
// The trajectory dots and the live actor use the same descent rate.
float Entity::chargeY(float steps) const {
    return object.name == "drake" ? targetY : toward(y,targetY,3.4f*steps);
}

bool Campaign::blockedShot(float x, float y, float r) const {
    for (const auto& tile : stage.terrain) {
        if (!tile.decorative && !tile.plank && overlaps(x-r,x+r,tile.x,tile.x+tile.w) &&
            overlaps(y-r,y+r,tile.y,tile.y+tile.h)) return true;
    }
    for (auto i : shutters) {
        const auto& e = entities[i];
        if (!e.removed && std::abs(x-e.x) < e.object.parameter/2+r &&
            overlaps(y-r,y+r,e.y,e.y+e.object.secondary)) return true;
    }
    for (const auto& z : stage.channels)
        if (z.hitsPost(x,y,r,progress.ticks)) return true;
    return false;
}

void Campaign::updateEnemy(Entity& enemy, Input input, float lastY) {
    const Object& o = enemy.object;
    const auto kind = o.name;
    const float age = progress.ticks * dt;
    const float phase = age * 2.4f + float(o.id % 13);
    const float oldX = enemy.x;
    const bool wisp = kind == "wisp", guard = kind == "gator", plant = kind == "plant";
    const bool drake = kind == "drake", diver = kind == "diver";
    const bool bee = kind == "bee" || kind == "stormbee";
    const float radius = guard || drake ? 15.f : wisp ? 13.f : 11.f;
    const float dx = courier.x - enemy.x, dy = courier.y - enemy.y;

    // A patrol's home altitude identifies its deck, even while it pursues
    // Pip. An adjacent floor is a ceiling or a landing, never a target.
    auto flightBounds = [&] {
        const float size = wisp ? 34.f : drake ? 23.f : 18.f;
        float low = size, high = stage.height;
        enemy.x = std::clamp(enemy.x, radius, stage.width-radius);
        // Keep patrols in the airspace between posts, even during a dive.
        // A flyer on the far side can't chase Pip through a solid shutter.
        auto stayOnSide = [&](float center, float extent) {
            if (o.x < center) enemy.x = std::min(enemy.x,center-extent-radius);
            else enemy.x = std::max(enemy.x,center+extent+radius);
        };
        for (const auto& z : stage.channels) {
            if (o.y <= z.top || o.y-size >= z.bottom || enemy.x < z.left || enemy.x > z.right) continue;
            for (const auto& post : z.gates) stayOnSide(post.x,13);
        }
        for (auto i : shutters) {
            const auto& wall = entities[i];
            if (!wall.removed && enemy.y > wall.y && enemy.y-size < wall.y+wall.object.secondary)
                stayOnSide(wall.x,wall.object.parameter/2);
        }
        for (const auto& t : stage.terrain) {
            if (t.decorative || t.plank || t.x >= enemy.x+radius || t.x+t.w <= enemy.x-radius) continue;
            if (t.y >= o.y) high = std::min(high, t.y);
            else if (t.y+t.h <= o.y) low = std::max(low, t.y+t.h+size);
            else if (oldX+radius <= t.x) enemy.x = t.x-radius;
            else if (oldX-radius >= t.x+t.w) enemy.x = t.x+t.w+radius;
        }
        if (low <= high) {
            enemy.y = std::clamp(enemy.y, low, high);
            if ((drake || diver) && enemy.timer>0 && (enemy.targetY < low || enemy.targetY > high)) {
                enemy.timer = 0;
            }
        }
    };
    if (enemy.hitDelay) --enemy.hitDelay;
    if (kind == "bird") {
        if (std::hypot(dx, dy) < 150 && std::abs(dy) < 70 && std::abs(enemy.x - o.x) < 150) {
            enemy.x = toward(enemy.x, courier.x, 54.f * dt);
            enemy.y += std::clamp(dy, -40.f, 40.f) * 2.1f * dt;
        } else {
            enemy.x = toward(enemy.x, o.x + std::sin(age * .9f) * o.parameter, 1);
            enemy.y = toward(enemy.y, o.y + std::sin(phase) * 15, 1);
        }
        flightBounds();
    } else if (wisp) {
        // Hold both the firing point and aim while the arrow is visible.
        // A player who leaves the marked lane should be able to dodge.
        if (enemy.timer > 0) {
            if (--enemy.timer == 0) {
                const float vx = enemy.targetX - enemy.x, vy = enemy.targetY - (enemy.y - 20);
                const float scale = 115 / std::max(1.f, std::hypot(vx,vy));
                sparks.push_back({enemy.x, enemy.y - 20, vx * scale, vy * scale, 0});
                enemy.timer = -114;
            }
        } else {
            enemy.x = toward(enemy.x,o.x + std::sin(age * .7f) * 22,1);
            enemy.y = toward(enemy.y,o.y + std::cos(age * 1.1f) * 16,1);
            flightBounds();
            const float vx = courier.x - enemy.x, vy = courier.y - 12 - (enemy.y - 20);
            const float distance = std::hypot(vx,vy);
            enemy.facing = vx < 0 ? -1 : 1;
            if (enemy.timer < 0) ++enemy.timer;
            else if (distance < 252 && distance > 12 && std::abs(vy) < 115) {
                enemy.timer = ticks(520);
                enemy.targetX = courier.x;
                enemy.targetY = courier.y-12;
                for (float d=6; d<distance; d+=6) {
                    if (blockedShot(enemy.x+vx*d/distance,enemy.y-20+vy*d/distance)) {
                        enemy.timer = -8;
                        break;
                    }
                }
            }
        }
    } else if (drake || diver) {
        // Lock the aim before launch. The courier can leave the marked
        // lane, stomp the attacker, or dash into it during its recovery.
        if (enemy.timer > 0) {
            if (drake) enemy.y = toward(enemy.y, enemy.targetY, 2.5f);
            if (--enemy.timer == 0) enemy.timer = -Entity::chargeTicks-Entity::recoveryTicks;
        } else if (enemy.timer < 0) {
            if (enemy.timer < -Entity::recoveryTicks) {
                enemy.x += enemy.facing * enemy.chargeSpeed();
                enemy.y = enemy.chargeY(1);
            }
            if (enemy.timer < -1) ++enemy.timer;
            // Use the last tick as recovery until the patrol is home.
            if (enemy.timer == -1) {
                enemy.x = toward(enemy.x, o.x, 1.7f);
                enemy.y = toward(enemy.y, o.y, 1.5f);
                if (enemy.x == o.x && enemy.y == o.y) enemy.timer = 0;
            }
        } else {
            enemy.x = toward(enemy.x, o.x + std::sin(age) * o.parameter * .5f, 1.5f);
            enemy.y = toward(enemy.y, o.y + std::sin(phase) * o.secondary, 1.5f);
            enemy.facing = dx < 0 ? -1 : 1;
            if (std::abs(dx) < 155 && std::abs(dy) < 114 && !enemy.hitDelay) {
                enemy.timer = drake ? 46 : 32;
                enemy.targetY = courier.y - 2;
            }
        }
        flightBounds();
    } else if (!plant) {
        const float rate = kind == "stormbee" ? 1.65f : kind == "crawler" ? 1.45f : .9f;
        const float x = o.x + std::sin(age * rate) * o.parameter;
        if (bee) {
            enemy.x = x;
            enemy.y = o.y + std::sin(phase * (kind == "stormbee" ? 1.3f : 1.f)) * o.secondary;
            flightBounds();
        } else {
            // A patrol never walks across a chute or out into thin air.
            for (const auto& t : stage.terrain) {
                if (t.decorative || t.y != o.y || o.x < t.x || o.x >= t.x + t.w) continue;
                const auto margin = std::min(t.w / 2, guard ? 15.f : 10.f);
                enemy.x = std::clamp(x, t.x + margin, t.x + t.w - margin);
                break;
            }
            if (kind == "hopper") enemy.y = o.y - 26 * std::max(0.f, std::sin(phase));
        }
    }
    if (!drake && !diver && !wisp && enemy.x != oldX) enemy.facing = enemy.x < oldX ? -1 : 1;
    const int hp = guard ? 3 : wisp || drake ? 2 : 1;
    const float bodyH = wisp ? 20.f : plant ? 12.f : guard ? 11.f : 8.f;
    if (enemy.hitDelay || !near(courier, enemy.x, enemy.y - bodyH, radius, wisp ? 13.f : bodyH + 1)) return;
    const bool stomp = !wisp && !plant && !guard && courier.vy >= 0 && lastY <= enemy.y - 11;
    if (dashTime || stomp) {
        if (++enemy.hits >= hp) defeat(enemy);
        else {
            enemy.hitDelay = 32;
            if (wisp) enemy.timer = -102;
            if (drake) enemy.timer = -1;
            emit(Cue::stomp,enemy.x,enemy.y-10);
        }
        if (!dashTime && !wind) {
            variableJump = false;
            courier.vy = input.jumpHeld ? -298.f : -205.f;
            courier.grounded = false;
            courier.flaps = int(content::maxFlaps) + (tripleTicks() > 0);
        }
    } else hurt(enemy.x);
}

void Campaign::updateBaron(Input input, float lastY) {
    using State = Baron::State;
    using Attack = Baron::Attack;
    auto& b = baron;
    if (!b.maxHp || b.state == State::defeated) return;
    const int phase = std::min(3, stage.bossPhase + progress.bossHits / 2);
    auto start = [&](State state, int duration) { b.state = state; b.timer = duration; };
    if (b.timer > 0) --b.timer;
    switch (b.state) {
    case State::defeated: return;
    case State::dormant:
        // The flagship has a second flag on the far side of the arena.
        // A restart there must also wake the Baron and open the way out.
        if (courier.x >= b.home - 260) {
            // The launchers are offscreen during the fight. Leave the
            // marked attack lanes clear of stray rolling barrels.
            barrels.clear();
            start(State::approach, 66);
        }
        return;
    case State::approach:
        b.x = toward(b.x, b.home, 3);
        b.facing = courier.x < b.x ? -1 : 1;
        // Bank onto the next attack lane before marking it. No teleport
        // from the high hover to the player's feet on the first warning.
        if (b.timer == 18)
            b.attack = static_cast<Attack>((b.cycle++ + stage.chapter / 5) % (phase == 1 ? 2 : 3));
        if (b.timer > 18) b.y = toward(b.y,b.floor - 60 + std::sin(progress.ticks * .05f) * 7,3);
        else {
            const float lane = b.attack == Attack::sweep ? 1.f : b.attack == Attack::flame ? 21.f : 70.f;
            b.y = toward(b.y,b.floor-lane,4);
        }
        if (b.timer == 0) {
            start(State::warning, 78 - phase * 6);
            emit(Cue::warning,b.x,b.y);
        }
        return;
    case State::warning:
        if (b.timer) return;
        if (b.attack == Attack::volley) {
            for (int i = -1; i <= 1; ++i)
                sparks.push_back({b.x, b.y - 18, b.facing * 130.f, 64.f + 48.f * i, 0});
        }
        start(State::attack, 48);
        [[fallthrough]];
    case State::attack: {
        // Exactly the visible attack ticks can hurt. The gold opening
        // never deals contact damage, including the first open frame.
        if (!b.timer) { start(State::open, 165 - phase * 12); return; }
        bool contact = false;
        if (b.attack == Attack::sweep) {
            b.x += b.facing * 3.25f;
            contact = near(courier, b.x, b.y - 17, 26, 17);
        } else if (b.attack == Attack::flame) {
            contact = near(courier, b.x + b.facing * 92, b.y, 92, 9);
        }
        if (contact && !dashTime) hurt(b.x);
        return;
    }
    case State::open: {
        b.y = toward(b.y, b.floor - 4, 4.f);
        const bool stomp = courier.vy > 0 && lastY < b.y - 20;
        if ((dashTime || stomp) && near(courier, b.x, b.y - 20, 30, 20)) {
            ++progress.bossHits;
            progress.score += 450;
            needsSave = true;
            emit(Cue::stomp,b.x,b.y-20);
            variableJump = false;
            courier.vy = input.jumpHeld ? -305 : -228;
            courier.grounded = false;
            courier.flaps = int(content::maxFlaps);
            invulnerability = std::max(invulnerability, 48);
            if (progress.bossHits == b.maxHp) {
                start(State::defeated, 0);
                sparks.clear();
                openGate("escape");
                emit(Cue::unlock,b.x,b.y-20);
            } else start(State::retreat, 34);
        } else if (!b.timer) start(State::retreat, 32);
        return;
    }
    case State::retreat:
        b.y = toward(b.y, b.floor - 72, 3.f);
        b.x = toward(b.x, b.home, 3.f);
        if (!b.timer) start(State::approach, 53);
        return;
    }
}
