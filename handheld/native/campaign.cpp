#include "campaign.hpp"
#include "acorn_trail.hpp"
#include "stages.inc"

#include <algorithm>
#include <cmath>

namespace bw {
namespace {

constexpr float dt = 1.0f / 60;
constexpr float halfWidth = 7, height = 24;
constexpr int ticks(float ms) { return static_cast<int>((ms * 60 + 999) / 1000); }

bool has(const std::vector<std::uint32_t>& ids, std::uint32_t id) {
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

bool near(const Courier& player, float x, float y, float w, float h) {
    return std::abs(player.x - x) < w + halfWidth && player.y > y - h && player.y - height < y + h;
}

bool passesFlag(const StageData& stage, const Courier& p, const Entity& flag) {
    if (near(p, flag.x, flag.y - 15, 13, 18)) return true;
    // Keep the flag when jumping or taking the upper planks. A solid
    // floor separates different routes, as does the pitch of a tower.
    const float reach = stage.route == Route::trail ? 160.f : 96.f;
    if (std::abs(p.x-flag.x) >= 20 || p.y >= flag.y || p.y < flag.y-reach) return false;
    return std::ranges::none_of(stage.terrain, [&](const auto& t) {
        return !t.plank && !t.decorative && t.y >= p.y && t.y < flag.y && t.x <= flag.x && flag.x < t.x+t.w;
    });
}

bool overlaps(float a, float b, float c, float d) { return a < d && b > c; }

const StageData& stageById(int id) {
    for (const auto& stage : content::stages) if (stage.id == id) return stage;
    return content::stages[0];
}

float toward(float current, float target, float by) {
    return current < target ? std::min(current + by, target) : std::max(current - by, target);
}

}

WeatherPhase weatherPhase(const Object& hazard, std::uint32_t tick) {
    // Keep warning art and hit detection on the same pause-safe clock.
    const auto period = ticks(hazard.parameter);
    const auto local = (tick + ticks(hazard.secondary)) % period;
    if (local < 48) return WeatherPhase::warning;
    if (local < (hazard.kind == ObjectKind::steam ? 88u : 69u)) return WeatherPhase::active;
    return WeatherPhase::idle;
}

float weatherHeight(const Object& hazard) { return hazard.kind == ObjectKind::steam ? 52 : 96; }

Campaign::Campaign(const Snapshot& saved) : stage(stageById(saved.stageId)), progress(saved) {
    progress.stageId = stage.id;
    entities.reserve(stage.objects.size());
    cues.reserve(12);
    barrels.reserve(32);
    for (const auto& object : stage.objects) {
        if (object.kind == ObjectKind::gate) shutters.push_back(entities.size());
        entities.push_back({object, object.x, object.y, 0,
            has(progress.collected, object.id) || has(progress.defeated, object.id)});
        if (object.kind == ObjectKind::letter && !entities.back().removed) ++letters;
        if (object.kind == ObjectKind::boss) {
            baron.home = object.x;
            baron.floor = object.y + stage.tile * 3;
            baron.maxHp = stage.baronHearts();
        }
    }
    for (const auto& e : entities)
        if (e.object.kind == ObjectKind::lever && e.removed) openGate(e.object.name);
    respawn();
}

unsigned Campaign::gemMask() const {
    unsigned mask = 0, bit = 1;
    for (const auto& e : entities) if (e.object.kind == ObjectKind::gem) {
        if (e.removed) mask |= bit;
        bit <<= 1;
    }
    return mask;
}

void Campaign::openGate(std::string_view name) {
    for (auto i : shutters) if (entities[i].object.name == name) entities[i].removed = true;
}

void Campaign::respawn() {
    courier = {};
    wind=nullptr;
    flapWait = 0;
    carryX=0;
    blocked = GateHint::clear;
    sparks.clear();
    courier.x = stage.spawnX;
    courier.y = stage.spawnY;
    for (const auto& entity : entities) {
        if (entity.object.kind == ObjectKind::checkpoint && entity.object.id == progress.checkpoint) {
            courier.x = entity.object.x;
            courier.y = entity.object.y;
            break;
        }
    }
    coyote = ticks(content::coyoteMs);
    jumpBuffer = dashBuffer = flapCooldown = dashCooldown = dashTime = 0;
    invulnerability = ticks(content::hurtIFramesMs);
    // A resumed delivery keeps the unspent part of each pickup. Losing
    // a life clears it before respawn, just as it does in a continuous run.
    courier.flaps = int(content::maxFlaps) + (tripleTicks() > 0);
    combo = comboTimer = dropTime = 0;
    ladder = nullptr;
    variableJump = false;
    waitForLadderRelease = false;
    barrels.clear();
    hintTimer = 0;
    if (baron.maxHp) {
        baron.state = progress.bossHits >= baron.maxHp ? Baron::State::defeated : Baron::State::dormant;
        if (baron.state == Baron::State::defeated) openGate("escape");
        baron.x = baron.home;
        baron.y = baron.floor - 54;
        baron.timer = baron.cycle = 0;
    }
    for (auto& entity : entities) {
        entity.hits=entity.hitDelay=0;
        entity.facing=-1;
        entity.x = entity.object.x;
        entity.y = entity.object.y;
        entity.previousY = entity.y;
        entity.timer = entity.object.kind == ObjectKind::barrelSpawner ? ticks(900 + entity.object.speed) : 0;
        if (entity.object.kind == ObjectKind::fallingPlatform || entity.object.kind == ObjectKind::tutorial) entity.removed = false;
    }
}

void Campaign::step(Input input) {
    cues.clear();
    pickup = {};
    if (status != Status::playing) return;
    ++progress.ticks;
    auto& power = progress.boosts;
    for (auto* timer : {&power.priority, &power.triple, &power.magnet, &power.swift, &power.coat}) {
        if (*timer > 0 && !--*timer) progressChanged = true;
    }
    for (auto* timer : {&coyote, &jumpBuffer, &dashBuffer, &flapCooldown, &dashCooldown, &dashTime,
                       &invulnerability, &comboTimer, &hintTimer, &dropTime}) {
        if (*timer > 0) --*timer;
    }
    updatePlatforms();
    if (wind) { fly(input); return; }
    if (courier.grounded) {
        coyote = ticks(content::coyoteMs);
        courier.flaps = static_cast<int>(content::maxFlaps) + (tripleTicks() > 0);
    } else if (!tripleTicks()) courier.flaps = std::min(courier.flaps, static_cast<int>(content::maxFlaps));
    if (input.jump) jumpBuffer = ticks(content::jumpBufferMs);
    if (input.dash) dashBuffer = ticks(140);
    const float lastY = courier.y;
    if (climb(input)) {
        interact(input, lastY);
        rollBarrels(input);
        if (progressChanged && progress.ticks % 150 == 0) needsSave = true;
        return;
    }
    if (input.vertical > 0.55f && courier.grounded) dropTime = ticks(160);

    const auto horizontal = std::clamp(input.horizontal, -1.0f, 1.0f);
    if (horizontal && !dashTime) courier.facing = horizontal < 0 ? -1 : 1;
    if (dashBuffer && !dashCooldown) {
        dashBuffer = 0;
        dashTime = ticks(content::dashMs);
        dashCooldown = ticks(content::dashCooldownMs);
        courier.vy = std::min(courier.vy, 30.0f);
        emit(Cue::dash);
    }
    if (dashTime) courier.vx = courier.facing * content::dashSpeed;
    else {
        const float rate = horizontal ? (courier.grounded ? content::groundAccel : content::airAccel)
                                      : (courier.grounded ? content::groundDecel : content::airDrag);
        courier.vx = toward(courier.vx, horizontal * content::runSpeed * (swiftTicks() ? 1.35f : 1.f), rate * dt);
    }

    // A dash changes horizontal speed, not eligibility for a ground jump.
    if (jumpBuffer && coyote) {
        // Four percent more launch speed gives a held jump about six extra pixels.
        courier.vy = content::jumpVelocity * 1.04f;
        variableJump = true;
        coyote = jumpBuffer = 0;
        emit(Cue::jump);
    } else if (jumpBuffer && courier.flaps > 0 && !flapCooldown) {
        courier.vy = std::min(-90.0f, courier.vy * 0.2f + content::flapImpulse);
        variableJump = true;
        --courier.flaps;
        flapCooldown = ticks(content::flapCooldownMs);
        jumpBuffer = 0;
        emit(Cue::flap);
    }
    // Only a deliberate jump or flap can be shortened by releasing A.
    // A spring, rebound or updraft should lift a hands-off courier too.
    if (courier.vy >= 0) variableJump = false;
    const float cut = variableJump && !input.jumpHeld ? content::jumpCutGravity : 0;
    courier.vy = std::min(content::maxFall, courier.vy + (content::gravity + cut) * dt);
    const float beforeX=courier.x;
    const bool heavyFall = !courier.grounded && courier.vy > 295;
    move();
    if (courier.grounded && heavyFall) emit(Cue::land);
    for (const auto& zone : stage.channels) {
        if (courier.y < zone.top + height || courier.y > zone.bottom + 10) continue;
        if (courier.x >= zone.left && courier.x < zone.right && beforeX < zone.right) {
            wind=&zone;
            courier.y=std::clamp(courier.y,zone.top+24,zone.bottom-4);
            courier.vy=0;
            courier.grounded=false;
            variableJump = false;
            coyote=jumpBuffer=dashBuffer=dashTime=flapWait=0;
            emit(Cue::magic,courier.x,courier.y-12);
            break;
        }
    }
    if (courier.y > stage.height + 60) { loseLife(); return; }
    interact(input, lastY);
    rollBarrels(input);
    if (progressChanged && progress.ticks % 150 == 0) needsSave = true;
}

void Campaign::fly(Input input) {
    const float lastY=courier.y;
    if(input.dash && !dashCooldown) {
        dashTime=ticks(content::dashMs);
        dashCooldown=ticks(content::dashCooldownMs);
        emit(Cue::dash);
    }
    if(content::motion.step(*wind,courier,flapWait,input.jump)) emit(Cue::flap);
    GateHint stopped = GateHint::clear;
    for(const auto& gate:wind->gates) {
        const auto gap=gate.opening(wind->top,wind->bottom,progress.ticks);
        if(!gap.blocked(courier)) continue;
        if(courier.x-content::motion.speed*dt<=gap.x-18+.01f) {
            courier.x=gap.x-18;
            courier.vx=0;
            if (!waitingAtGate()) emit(Cue::crack);
            stopped = courier.y > gap.bottom ? GateHint::rise : GateHint::dip;
        } else {
            // Stay in the opening as it moves around the courier.
            courier.y=std::clamp(courier.y,gap.top+24,gap.bottom);
            courier.vy=0;
        }
    }
    blocked=stopped;
    // A channel can dip below its landing. Ease the last stretch upward
    // once clear of the last gate, so even the lowest approach reaches the
    // bank with the whole collision box above it.
    const float arrive = wind->right-halfWidth;
    const float ramp = std::max(1.f, arrive-wind->gates.back().x-18);
    if (courier.x < wind->left+halfWidth || courier.x > arrive-ramp) {
        for (const auto& t : stage.terrain) {
            if (t.plank || t.decorative || t.y < wind->top+height || t.y > wind->bottom) continue;
            float floor = wind->bottom-4;
            if (t.x < wind->left && t.x+t.w == wind->left && courier.x-halfWidth < wind->left)
                floor = t.y;
            if (t.x <= wind->right && t.x+t.w > wind->right)
                floor = std::min(floor, std::lerp(t.y, wind->bottom-4, std::clamp((arrive-courier.x)/ramp,0.f,1.f)));
            if (courier.y > floor) {
                courier.y = floor;
                courier.vy = std::min(0.f,courier.vy);
            }
        }
    }
    if(courier.x>=wind->right) {
        courier.x=wind->right;
        for(const auto& t:stage.terrain) if(!t.plank && !t.decorative && t.x<=wind->right && t.x+t.w>wind->right && courier.y>=t.y) {
            courier.y=t.y;
            courier.vy=0;
            courier.grounded=true;
        }
        wind=nullptr;
        blocked = GateHint::clear;
        courier.flaps=int(content::maxFlaps)+(tripleTicks() > 0);
    }
    interact(input,lastY);
    if(progressChanged && progress.ticks%150==0) needsSave=true;
}

void Campaign::updatePlatforms() {
    carryX = 0;
    const auto tick = progress.ticks;
    for (auto& e : entities) {
        const auto& o = e.object;
        if (o.kind == ObjectKind::spring && e.timer > 0) --e.timer;
        if (o.kind == ObjectKind::fallingPlatform && e.timer > 0 && --e.timer == 0) {
            if (!e.removed) { e.removed = true; e.timer = ticks(4200); }
            else if (near(courier, e.x, e.y+6, o.parameter/2, 6)) e.timer = 15;
            else e.removed = false;
        }
        if (o.kind != ObjectKind::mover && o.kind != ObjectKind::conveyor) continue;
        const float prevX = e.x, prevY = e.y;
        e.previousY = prevY;
        if (o.kind == ObjectKind::mover) {
            const float time = std::max(0.f, (float(tick) - 15) * dt);
            const float offset = o.secondary * .5f * (1 - std::cos(time * o.speed * 3.14159265f / std::abs(o.secondary)));
            if (o.name == "x") e.x = o.x + offset; else e.y = o.y + offset;
        }
        if (wind || ladder || !courier.grounded || std::abs(courier.y - prevY) > .1f ||
            std::abs(courier.x - prevX) >= o.parameter / 2 + halfWidth) continue;
        if (o.kind == ObjectKind::conveyor) carryX = o.secondary * dt;
        else {
            carryX = e.x - prevX;
            // A one-way lift can move past a deck. Its passenger must
            // stop at the ceiling on the way up and the floor on descent.
            float at = e.y;
            if (at != prevY) {
                for (const auto& t : stage.terrain) {
                    if (t.decorative || t.plank || !overlaps(courier.x-halfWidth,courier.x+halfWidth,t.x,t.x+t.w)) continue;
                    const float under = t.y + t.h + height;
                    if (courier.y >= under && at < under) at = under;
                    if (courier.y <= t.y && at > t.y) at = t.y;
                }
            }
            if (at != e.y) e.previousY = e.y;
            courier.y = at;
        }
    }
}

bool Campaign::climb(Input input) {
    // Leaving a rung with Up held must not cancel the jump on the next tick.
    if (std::abs(input.vertical) < 0.4f || courier.grounded) waitForLadderRelease = false;
    if (!ladder && !waitForLadderRelease && std::abs(input.vertical) > 0.45f && !dashTime) {
        for (const auto& object : stage.objects) {
            if (object.kind != ObjectKind::ladder || std::abs(courier.x - object.x) > 11) continue;
            if (courier.y < object.y - 3 || courier.y > object.y + object.parameter + 6) continue;
            if (input.vertical < 0 && courier.y <= object.y + 2) continue;
            // Down cannot descend past the last rung. Keep horizontal control at the base.
            if (input.vertical > 0 && courier.y >= object.y + object.parameter) continue;
            ladder = &object;
            break;
        }
    }
    if (!ladder) return false;
    if (input.jump || input.dash || (std::abs(input.horizontal) > 0.5f && std::abs(input.vertical) < 0.4f)) {
        // The rails cut through solid decks. Detaching at a hatch must
        // put Pip on a free side of the deck before horizontal collisions.
        for (const auto& t : stage.terrain) {
            if (t.decorative || t.plank || t.y != ladder->y || ladder->x < t.x || ladder->x >= t.x+t.w) continue;
            const float under = t.y + t.h + height;
            if (courier.y <= t.y || courier.y >= under) continue;
            courier.y = input.jump || courier.y-t.y <= under-courier.y ? t.y : under;
            break;
        }
        coyote = ticks(content::coyoteMs);
        waitForLadderRelease = input.jump || input.dash;
        ladder = nullptr;
        return false;
    }
    courier.x = ladder->x;
    courier.vx = courier.vy = 0;
    variableJump = false;
    courier.y = std::clamp(courier.y + input.vertical * content::climbSpeed * dt, ladder->y, ladder->y + ladder->parameter);
    courier.grounded = courier.y == ladder->y || courier.y == ladder->y + ladder->parameter;
    if (courier.grounded) {
        // Give Pip a chance to move when a barrel crosses the top rung.
        if (courier.y == ladder->y) invulnerability = std::max(invulnerability, 21);
        ladder = nullptr;
    }
    return true;
}

void Campaign::move() {
    auto [x, y, vx, vy, facing, flaps, grounded] = courier;
    const float idealX = std::clamp(x + vx * dt + carryX, halfWidth, stage.width - halfWidth);
    float nextX = idealX;
    auto stopAt = [&](float left, float right) {
        if (x + halfWidth <= left && nextX + halfWidth > left) nextX = left - halfWidth;
        if (x - halfWidth >= right && nextX - halfWidth < right) nextX = right + halfWidth;
    };
    for (const auto& block : stage.terrain) {
        if (block.decorative || block.plank || !overlaps(y - height, y - 0.01f, block.y, block.y + block.h)) continue;
        stopAt(block.x, block.x + block.w);
    }
    for (auto i : shutters) {
        const auto& e = entities[i];
        if (!e.removed && overlaps(y - height, y - .01f, e.y, e.y + e.object.secondary))
            stopAt(e.x - e.object.parameter / 2, e.x + e.object.parameter / 2);
    }
    // A dash can travel more than half a body in a tick. Enforce the
    // one-way landing before checking the floor at the new position.
    // Other storeys of a tower must still be free to cross underneath.
    float nextY = y + vy * dt;
    for (const auto& zone : stage.channels) {
        if (std::min(y,nextY) > zone.bottom + 10) continue;
        if (x >= zone.right && nextX < zone.right) nextX = zone.right;
        // A very high jump can sail over the start of the current. Let
        // Pip fall into it in front of the first post, never inside one.
        const float first = zone.gates.front().x - 11 - halfWidth;
        if (x <= first && nextX > first) nextX = first;
    }
    if (nextX != idealX) courier.vx = 0;
    courier.x = nextX;
    if (nextY < height) { nextY = height; courier.vy = 0; }
    courier.grounded = false;
    auto land = [&](float left, float right, float top, float rise = 0.f) {
        if (vy >= 0 && y <= top + rise + 0.01f && nextY >= top && overlaps(nextX - halfWidth, nextX + halfWidth, left, right)) {
            nextY = top;
            courier.grounded = true;
            return true;
        }
        return false;
    };
    for (const auto& block : stage.terrain) {
        if (block.decorative || (block.plank && dropTime)) continue;
        land(block.x, block.x + block.w, block.y);
        const auto bottom = block.y + block.h;
        if (!block.plank && vy < 0 && y - height >= bottom && nextY - height < bottom
            && overlaps(nextX - halfWidth, nextX + halfWidth, block.x, block.x + block.w)) {
            nextY = bottom + height;
            courier.vy = 0;
        }
    }
    for (auto& platform : entities) {
        if (platform.removed) continue;
        const auto radius = platform.object.parameter / 2;
        if (platform.object.kind == ObjectKind::gate || platform.object.kind == ObjectKind::mover ||
            platform.object.kind == ObjectKind::conveyor) {
            const float rise = platform.object.kind == ObjectKind::mover ? std::max(0.f, platform.previousY-platform.y) : 0;
            if (!dropTime || platform.object.kind != ObjectKind::mover) land(platform.x - radius, platform.x + radius, platform.y, rise);
            const auto bottom = platform.y + platform.object.secondary;
            if (platform.object.kind == ObjectKind::gate && vy < 0 && y - height >= bottom && nextY - height < bottom
                && overlaps(nextX - halfWidth, nextX + halfWidth, platform.x - radius, platform.x + radius)) {
                nextY = bottom + height;
                courier.vy = 0;
            }
            continue;
        }
        if (platform.object.kind != ObjectKind::fallingPlatform) continue;
        if (!dropTime && land(platform.x - radius, platform.x + radius, platform.y) && !platform.timer) {
            platform.timer = ticks(410);
            emit(Cue::crack);
        }
    }
    if (courier.grounded) courier.vy = 0;
    courier.y = nextY;
}

void Campaign::defeat(Entity& entity) {
    if (entity.removed) return;
    entity.removed = true;
    progressChanged = true;
    progress.defeated.push_back(entity.object.id);
    progress.score += 110;
    emit(Cue::stomp,entity.x,entity.y-10);
}

#include "encounters.inc"

void Campaign::interact(Input input, float lastY) {
    const int deaths = progress.deaths;
    updateBaron(input, lastY);
    if (deaths != progress.deaths) return;
    for(auto& spark:sparks) {
        spark.x+=spark.vx*dt;
        spark.y+=spark.vy*dt;
        if (++spark.age >= 180 || blockedShot(spark.x,spark.y)) {
            spark.age = 180;
            continue;
        }
        if (near(courier,spark.x,spark.y,4,4)) {
            spark.age = 180;
            if (dashTime) {
                emit(Cue::stomp,spark.x,spark.y);
            } else {
                hurt(spark.x);
                if (deaths!=progress.deaths) return;
            }
        }
    }
    std::erase_if(sparks,[](const Spark& s){return s.age>=180;});
    for (auto& entity : entities) {
        if (entity.removed) continue;
        const auto& object = entity.object;
        if (magnetTicks() && object.kind == ObjectKind::coin && std::hypot(courier.x - entity.x, courier.y - 12 - entity.y) < 100) {
            entity.x = toward(entity.x, courier.x, 4);
            entity.y = toward(entity.y, courier.y - 12, 4);
        }
        if (object.kind == ObjectKind::enemy) {
            updateEnemy(entity, input, lastY);
        } else if (object.kind == ObjectKind::updraft && !wind && !ladder &&
                   courier.x >= entity.x && courier.x <= entity.x + object.parameter &&
                   courier.y - 12 >= entity.y && courier.y - 12 <= entity.y + object.secondary) {
            variableJump = false;
            if (courier.vy > -205.f) courier.vy = std::max(-205.f, courier.vy - 1680.f * object.speed * dt);
            courier.grounded = false;
        } else if ((object.kind == ObjectKind::lever || object.kind == ObjectKind::letter) &&
                   near(courier, entity.x, entity.y - 11, 10, 12)) {
            entity.removed = true;
            progress.collected.push_back(object.id);
            needsSave = true;
            if (object.kind == ObjectKind::letter) {
                --letters;
                progress.score += 250;
                emit(Cue::letter,entity.x,entity.y-13);
            } else {
                openGate(object.name);
                progress.score += 150;
                emit(Cue::unlock,entity.x,entity.y-13);
            }
        } else if (object.kind == ObjectKind::spikes && near(courier, entity.x, entity.y - 5, object.parameter / 2, 5)) {
            hurt(entity.x);
        } else if ((object.kind == ObjectKind::steam || object.kind == ObjectKind::lightning) &&
                   !coatTicks() && weatherPhase(object, progress.ticks) == WeatherPhase::active) {
            const float half = weatherHeight(object) / 2;
            if (near(courier, entity.x, entity.y - half, object.speed / 2, half)) hurt(entity.x);
        } else if (object.kind == ObjectKind::tutorial && near(courier, entity.x, entity.y, 16, 50)) {
            keyboardHint = object.name;
            padHint = object.alternate;
            hintTimer = ticks(3400);
            entity.removed = true;
        } else if (object.kind == ObjectKind::spring && !wind && !ladder && courier.vy >= 0 &&
                   courier.y <= entity.y+1 && near(courier, entity.x, entity.y - 3, 8, 5)) {
            entity.timer = 13;
            courier.vy = -object.parameter;
            variableJump = false;
            coyote = jumpBuffer = 0;
            courier.grounded = false;
            courier.flaps = static_cast<int>(content::maxFlaps) + (tripleTicks() > 0);
            emit(Cue::jump);
        } else if (object.kind == ObjectKind::checkpoint && passesFlag(stage, courier, entity)) {
            if (object.id != progress.checkpoint) {
                progress.checkpoint = object.id;
                progress.hearts = 3;
                needsSave = true;
                emit(Cue::checkpoint,entity.x,entity.y-13);
            }
        } else if (object.kind == ObjectKind::exit && exitReady() && near(courier, entity.x, entity.y - 14, 12, 17)) {
            progress.score += 1000 + progress.hearts * 200;
            if (!progress.deaths) progress.score += std::max(0, stage.par * 10 - static_cast<int>(progress.ticks / 6));
            status = Status::cleared;
            needsSave = true;
            emit(Cue::delivery,entity.x,entity.y-13);
            return;
        } else if ((object.kind == ObjectKind::coin || object.kind == ObjectKind::gem || object.kind == ObjectKind::windCrystal || object.kind == ObjectKind::powerup)
                   && near(courier, entity.x, entity.y, 7, 8)) {
            entity.removed = true;
            progressChanged = true;
            progress.collected.push_back(object.id);
            if (object.kind == ObjectKind::coin) {
                ++progress.coins;
                combo = comboTimer ? std::min(9, combo + 1) : 1;
                comboTimer = ticks(1500);
                progress.score += (20 + (combo - 1) * 5) * (priorityTicks() > 0 ? 2 : 1);
                emit(Cue::coin,entity.x,entity.y);
                if (progress.coins % 40 == 0) {
                    ++progress.lives;
                    progress.hearts = 3;
                    emit(Cue::life);
                }
            } else if (object.kind == ObjectKind::windCrystal) {
                courier.flaps=int(content::maxFlaps)+(tripleTicks() > 0);
                invulnerability=std::max(invulnerability,ticks(900));
                emit(Cue::magic,entity.x,entity.y);
            } else if (object.kind == ObjectKind::gem) {
                needsSave = true;
                progress.score += 300;
                emit(Cue::gem,entity.x,entity.y);
            } else {
                emit(Cue::magic,entity.x,entity.y);
                pickup = object.name;
                needsSave = true;
                auto& power = progress.boosts;
                if (object.name == "shield") power.shield = true;
                else if (object.name == "swift") power.swift = ticks(object.parameter);
                else if (object.name == "heart") progress.hearts = std::min(3, progress.hearts + 1);
                else if (object.name == "stormcoat") power.coat = ticks(object.parameter);
                else if (object.name == "priority") power.priority = ticks(object.parameter);
                else if (object.name == "triple") { power.triple = ticks(object.parameter); courier.flaps = 3; }
                else if (object.name == "magnet") power.magnet = ticks(object.parameter);
                else if (object.name == "life") { ++progress.lives; progress.hearts = 3; emit(Cue::life); }
                else if (object.name == "nova") {
                    std::erase_if(barrels, [&](const RollingBarrel& b) {
                        return b.variant != "armored" && std::hypot(b.x - courier.x, b.y - courier.y) < 150;
                    });
                    for (auto& target : entities) {
                        if (target.object.kind == ObjectKind::enemy
                            && std::hypot(target.x - courier.x, target.y - courier.y) < 150) defeat(target);
                    }
                }
            }
        }
        if (deaths != progress.deaths || status != Status::playing) return;
    }
}

void Campaign::rollBarrels(Input input) {
    if (status != Status::playing || baron.active()) return;
    for (auto& source : entities) {
        if (source.object.kind != ObjectKind::barrelSpawner || --source.timer > 0) continue;
        const auto& object = source.object;
        source.timer = ticks(object.parameter);
        const float speed = object.name == "fast" ? 128.f : object.name == "armored" ? 76.f : 96.f;
        barrels.push_back({source.x, source.y - 10, speed * object.secondary, 0, 0, object.name, false});
    }
    for (auto& barrel : barrels) {
        ++barrel.age;
        const auto previous = barrel.x;
        barrel.x += barrel.vx * dt;
        float y = barrel.y + barrel.vy * dt;
        if (barrel.x < 8 || barrel.x > stage.width - 8) {
            if (stage.chapter > 1) { barrel.removed = true; continue; }
            barrel.x = std::clamp(barrel.x, 8.0f, stage.width - 8.0f);
            barrel.vx = -barrel.vx;
        }
        const auto againstWall = [&](float left, float right, float top, float bottom) {
            return barrel.y+7.99f > top && barrel.y-7.99f < bottom &&
                ((previous+8 <= left && barrel.x+8 > left) || (previous-8 >= right && barrel.x-8 < right));
        };
        for (const auto& e : entities) {
            if (e.object.kind == ObjectKind::conveyor && std::abs(barrel.x-e.x) <= e.object.parameter/2 &&
                barrel.y+8 <= e.y && y+8 >= e.y) {
                y = e.y - 8;
                barrel.vy = 0;
            }
            if (e.removed || e.object.kind != ObjectKind::gate) continue;
            const float radius = e.object.parameter/2;
            if (againstWall(e.x-radius,e.x+radius,e.y,e.y+e.object.secondary)) barrel.removed = true;
        }
        barrel.vy = std::min(420.0f, barrel.vy + content::gravity * dt);
        for (const auto& block : stage.terrain) {
            if (!block.plank && !block.decorative && againstWall(block.x,block.x+block.w,block.y,block.y+block.h)) {
                barrel.removed = true;
                break;
            }
            if (block.decorative || barrel.x+8 <= block.x || barrel.x-8 >= block.x+block.w) continue;
            if (!block.plank && barrel.vy < 0 && barrel.y-8 >= block.y+block.h && y-8 < block.y+block.h) {
                y = block.y+block.h+8;
                barrel.vy = 0;
            }
            if (barrel.y + 8 <= block.y && y + 8 >= block.y) {
                y = block.y - 8;
                // If the timer expires in flight, bounce on the next landing.
                barrel.vy = 0;
                if (barrel.variant == "bouncing" && barrel.age >= barrel.nextBounce) {
                    barrel.vy = -210;
                    barrel.nextBounce = barrel.age + ticks(920);
                    break;
                }
            }
        }
        for (const auto& z : stage.channels)
            if (z.hitsPost(barrel.x,y,8,progress.ticks)) barrel.removed = true;
        if (barrel.removed) continue;
        barrel.y = y;
        if (barrel.age > 960 || y > stage.height + 24) { barrel.removed = true; continue; }
        if (!near(courier, barrel.x, barrel.y, 8, 8)) continue;
        if (barrel.variant != "armored" && (dashTime || (courier.vy > 0 && courier.y < barrel.y))) {
            barrel.removed = true;
            emit(Cue::stomp,barrel.x,barrel.y);
            if (!dashTime) {
                variableJump = false;
                courier.grounded = false;
                courier.vy = input.jumpHeld ? -298.0f : -205.0f;
            }
        } else {
            const float hazardX = barrel.x;
            const int before = progress.lives;
            hurt(hazardX);
            if (progress.lives != before) return;
        }
    }
    std::erase_if(barrels, [](const RollingBarrel& barrel) { return barrel.removed; });
}

void Campaign::hurt(float x) {
    // Pip's body passes through the deck at the ladder opening. A hazard
    // on the other side must not knock the courier back into solid tiles.
    if (protectedNow() || (ladder && courier.y - ladder->y < height + stage.tile * 2)) return;
    invulnerability = ticks(content::hurtIFramesMs);
    if (hasShield()) {
        progress.boosts.shield = false;
        emit(Cue::block,courier.x,courier.y-12);
        needsSave = true;
        return;
    }
    emit(Cue::hurt);
    progressChanged = true;
    ++progress.damage;
    if (--progress.hearts == 0) { loseLife(); return; }
    if (ladder) { ladder = nullptr; waitForLadderRelease = true; }
    variableJump = false;
    courier.vx = std::copysign(content::knockbackX, courier.x - x);
    courier.vy = content::knockbackY;
    courier.grounded = false;
    coyote = 0;
}

void Campaign::loseLife() {
    ++progress.deaths;
    progress.boosts = {};
    needsSave = true;
    emit(Cue::defeat);
    if (--progress.lives <= 0) { status = Status::gameOver; return; }
    progress.hearts = 3;
    respawn();
}

Snapshot Campaign::continuation() const {
    Snapshot run = progress;
    run.hearts = run.lives = 3;
    run.score = 0;
    return run;
}

void Campaign::continueDelivery() {
    if (status != Status::gameOver) return;
    progress = continuation();
    status = Status::playing;
    needsSave = true;
    respawn();
}

std::string_view Campaign::hint(bool gamepad) const {
    return hintTimer ? (gamepad ? padHint : keyboardHint) : std::string_view{};
}

}
