#include "campaign.hpp"
#include "acorn_trail.hpp"
#include "cloudvine.hpp"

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

bool overlaps(float a, float b, float c, float d) { return a < d && b > c; }

const StageData& stageById(int id) {
    for (const auto& stage : content::stages) if (stage.id == id) return stage;
    return content::stages[0];
}

float toward(float current, float target, float by) {
    return current < target ? std::min(current + by, target) : std::max(current - by, target);
}

}

Campaign::Campaign(const Snapshot& saved) : stage(stageById(saved.stageId)), progress(saved) {
    progress.stageId = stage.id;
    entities.reserve(stage.objects.size());
    cues.reserve(12);
    barrels.reserve(32);
    for (const auto& object : stage.objects) {
        entities.push_back({object, object.x, object.y, 0,
            has(progress.collected, object.id) || has(progress.defeated, object.id)});
    }
    respawn();
}

void Campaign::respawn() {
    courier = {};
    wind=nullptr;
    swift=flapWait=0;
    blocked=false;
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
    shield = false;
    priority = triple = magnet = combo = comboTimer = dropTime = 0;
    ladder = nullptr;
    waitForLadderRelease = false;
    barrels.clear();
    activeHint = nullptr;
    hintTimer = 0;
    for (auto& entity : entities) {
        entity.hits=0;
        entity.x = entity.object.x;
        entity.y = entity.object.y;
        entity.timer = entity.object.kind == ObjectKind::barrelSpawner ? ticks(900) : 0;
        if (entity.object.kind == ObjectKind::fallingPlatform || entity.object.kind == ObjectKind::tutorial) entity.removed = false;
    }
}

void Campaign::step(Input input) {
    cues.clear();
    if (status != Status::playing) return;
    ++progress.ticks;
    for (auto* timer : {&coyote, &jumpBuffer, &dashBuffer, &flapCooldown, &dashCooldown, &dashTime,
                       &invulnerability, &priority, &triple, &magnet, &comboTimer, &hintTimer, &dropTime, &swift}) {
        if (*timer > 0) --*timer;
    }
    if (wind) { fly(input); return; }
    if (courier.grounded) {
        coyote = ticks(content::coyoteMs);
        courier.flaps = static_cast<int>(content::maxFlaps) + (triple > 0);
    } else if (!triple) courier.flaps = std::min(courier.flaps, static_cast<int>(content::maxFlaps));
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
        cues.push_back(Cue::dash);
    }
    if (dashTime) courier.vx = courier.facing * content::dashSpeed;
    else {
        const float rate = horizontal ? (courier.grounded ? content::groundAccel : content::airAccel)
                                      : (courier.grounded ? content::groundDecel : content::airDrag);
        courier.vx = toward(courier.vx, horizontal * content::runSpeed * (swift ? 1.35f : 1.f), rate * dt);
    }

    // A dash changes horizontal speed, not eligibility for a ground jump.
    if (jumpBuffer && coyote) {
        // Four percent more launch speed gives a held jump about six extra pixels.
        courier.vy = content::jumpVelocity * 1.04f;
        coyote = jumpBuffer = 0;
        cues.push_back(Cue::jump);
    } else if (jumpBuffer && courier.flaps > 0 && !flapCooldown) {
        courier.vy = std::min(-90.0f, courier.vy * 0.2f + content::flapImpulse);
        --courier.flaps;
        flapCooldown = ticks(content::flapCooldownMs);
        jumpBuffer = 0;
        cues.push_back(Cue::flap);
    }
    const float cut = !input.jumpHeld && courier.vy < 0 ? content::jumpCutGravity : 0;
    courier.vy = std::min(content::maxFall, courier.vy + (content::gravity + cut) * dt);
    const float beforeX=courier.x;
    move();
    if(stage.id==3) for(const auto& zone:content::channels) {
        if(beforeX>=zone.right && courier.x<zone.right) courier.x=zone.right;
        if(beforeX<zone.left && courier.x>=zone.left) {
            wind=&zone;
            courier.y=std::clamp(courier.y,zone.top+24,zone.bottom-4);
            courier.vy=0;
            courier.grounded=false;
            coyote=jumpBuffer=dashBuffer=dashTime=flapWait=0;
            cues.push_back(Cue::magic);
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
        cues.push_back(Cue::dash);
    }
    if(content::motion.step(*wind,courier,flapWait,input.jump)) cues.push_back(Cue::flap);
    bool stopped=false;
    for(const auto& gate:wind->gates) {
        const auto gap=gate.opening(wind->top,wind->bottom,progress.ticks);
        if(!gap.blocked(courier)) continue;
        if(courier.x-content::motion.speed*dt<=gap.x-18+.01f) {
            courier.x=gap.x-18;
            courier.vx=0;
            if(!blocked) cues.push_back(Cue::crack);
            stopped=true;
        } else {
            // Stay in the opening as it moves around the courier.
            courier.y=std::clamp(courier.y,gap.top+24,gap.bottom);
            courier.vy=0;
        }
    }
    blocked=stopped;
    if(courier.x>=wind->right) {
        courier.x=wind->right;
        for(const auto& t:stage.terrain) if(!t.plank && !t.decorative && t.x==wind->right && courier.y>=t.y) {
            courier.y=t.y;
            courier.vy=0;
            courier.grounded=true;
        }
        wind=nullptr;
        courier.flaps=int(content::maxFlaps)+(triple>0);
    }
    interact(input,lastY);
    if(progressChanged && progress.ticks%150==0) needsSave=true;
}

bool Campaign::climb(Input input) {
    // Leaving a rung with Up held must not cancel the jump on the next tick.
    if (std::abs(input.vertical) < 0.4f || courier.grounded) waitForLadderRelease = false;
    if (!ladder && !waitForLadderRelease && std::abs(input.vertical) > 0.45f && !dashTime) {
        for (const auto& entity : entities) {
            const auto& object = entity.object;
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
        coyote = ticks(content::coyoteMs);
        waitForLadderRelease = input.jump || input.dash;
        ladder = nullptr;
        return false;
    }
    courier.x = ladder->x;
    courier.vx = courier.vy = 0;
    courier.y = std::clamp(courier.y + input.vertical * content::climbSpeed * dt, ladder->y, ladder->y + ladder->parameter);
    courier.grounded = courier.y == ladder->y || courier.y == ladder->y + ladder->parameter;
    if (courier.grounded) ladder = nullptr;
    return true;
}

void Campaign::move() {
    auto [x, y, vx, vy, facing, flaps, grounded] = courier;
    const float idealX = std::clamp(x + vx * dt, halfWidth, stage.width - halfWidth);
    float nextX = idealX;
    for (const auto& block : stage.terrain) {
        if (block.decorative || block.plank || !overlaps(y - height, y - 0.01f, block.y, block.y + block.h)) continue;
        if (vx > 0 && x + halfWidth <= block.x && nextX + halfWidth > block.x) nextX = block.x - halfWidth;
        if (vx < 0 && x - halfWidth >= block.x + block.w && nextX - halfWidth < block.x + block.w) nextX = block.x + block.w + halfWidth;
    }
    if (nextX != idealX) courier.vx = 0;
    courier.x = nextX;
    float nextY = y + vy * dt;
    courier.grounded = false;
    auto land = [&](float left, float right, float top) {
        if (vy >= 0 && y <= top + 0.01f && nextY >= top && overlaps(nextX - halfWidth, nextX + halfWidth, left, right)) {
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
        if (platform.object.kind != ObjectKind::fallingPlatform || platform.removed) continue;
        const auto radius = platform.object.parameter / 2;
        if (platform.timer > 0 && --platform.timer == 0) {
            platform.removed = true;
            continue;
        }
        if (!dropTime && land(platform.x - radius, platform.x + radius, platform.y) && !platform.timer) {
            platform.timer = ticks(410);
            cues.push_back(Cue::crack);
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
    cues.push_back(Cue::stomp);
}

void Campaign::interact(Input input, float lastY) {
    for(auto& spark:sparks) {
        spark.x+=spark.vx*dt;
        spark.y+=spark.vy*dt;
        if(++spark.age<180 && !dashTime && near(courier,spark.x,spark.y,4,4)) {
            spark.age=180;
            const int lives=progress.lives;
            hurt(spark.x);
            if(lives!=progress.lives) return;
        }
    }
    std::erase_if(sparks,[](const Spark& s){return s.age>=180;});
    for (auto& entity : entities) {
        if (entity.removed) continue;
        const auto& object = entity.object;
        if (magnet && object.kind == ObjectKind::coin && std::hypot(courier.x - entity.x, courier.y - 12 - entity.y) < 100) {
            entity.x = toward(entity.x, courier.x, 4);
            entity.y = toward(entity.y, courier.y - 12, 4);
        }
        if (object.kind == ObjectKind::enemy) {
            const auto age = progress.ticks * dt;
            const auto phase = age * 2.4f + static_cast<float>(object.id % 13);
            const bool wisp=object.name=="wisp";
            if(object.name=="bird") {
                const float dx=courier.x-entity.x, dy=courier.y-entity.y;
                if(std::hypot(dx,dy)<150 && std::abs(dy)<70) {
                    entity.x+=std::copysign(54.f*dt,dx);
                    entity.y+=std::clamp(dy,-40.f,40.f)*2.1f*dt;
                } else {
                    entity.x=toward(entity.x,object.x+std::sin(age*.9f)*object.parameter,1);
                    entity.y=toward(entity.y,object.y+std::sin(phase)*15,1);
                }
            } else if(wisp) {
                entity.x=object.x+std::sin(age*.7f)*22;
                entity.y=object.y+std::cos(age*1.1f)*16;
                const float dx=courier.x-entity.x, dy=courier.y-12-(entity.y-20);
                const float distance=std::hypot(dx,dy);
                if(entity.timer>0 && --entity.timer==0) {
                    const float scale=115/std::max(1.f,distance);
                    sparks.push_back({entity.x,entity.y-20,dx*scale,dy*scale,0});
                    entity.timer=-114;
                } else if(entity.timer<0) ++entity.timer;
                else if(!entity.timer && distance<280) entity.timer=ticks(420);
            } else {
                entity.x = object.x + std::sin(age * 0.9f) * object.parameter;
                entity.y = object.y;
            }
            if (object.name == "bee") entity.y += std::sin(phase) * object.secondary;
            if (object.name == "hopper") entity.y -= 26 * std::max(0.0f, std::sin(phase));
            if (!dashTime && entity.hits<0) entity.hits=1;
            if (near(courier, entity.x, entity.y - (wisp?20:8), wisp?13:11, wisp?13:9)) {
                if (dashTime) {
                    if(!wisp || entity.hits==1) defeat(entity);
                    else if(!entity.hits) { entity.hits=-1; entity.timer=-102; cues.push_back(Cue::stomp); }
                }
                else if (!wisp && object.name != "plant" && courier.vy >= 0 && lastY <= entity.y - 11) {
                    defeat(entity);
                    courier.vy = input.jumpHeld ? -298.0f : -205.0f;
                    courier.flaps = static_cast<int>(content::maxFlaps);
                } else hurt(entity.x);
            }
        } else if (object.kind == ObjectKind::tutorial && near(courier, entity.x, entity.y, 16, 50)) {
            activeHint = &object;
            hintTimer = ticks(3400);
            entity.removed = true;
        } else if (object.kind == ObjectKind::spring && courier.vy >= 0 && near(courier, entity.x, entity.y - 3, 8, 5)) {
            courier.vy = -object.parameter;
            courier.grounded = false;
            courier.flaps = static_cast<int>(content::maxFlaps);
            cues.push_back(Cue::jump);
        } else if (object.kind == ObjectKind::checkpoint && near(courier, entity.x, entity.y - 15, 13, 18)) {
            if (object.id != progress.checkpoint) {
                progress.checkpoint = object.id;
                progress.hearts = 3;
                needsSave = true;
                cues.push_back(Cue::checkpoint);
            }
        } else if (object.kind == ObjectKind::exit && near(courier, entity.x, entity.y - 14, 12, 17)) {
            progress.score += 1000 + progress.hearts * 200;
            if (!progress.deaths) progress.score += std::max(0, stage.par * 10 - static_cast<int>(progress.ticks / 6));
            status = Status::cleared;
            needsSave = true;
            cues.push_back(Cue::life);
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
                progress.score += (20 + (combo - 1) * 5) * (priority > 0 ? 2 : 1);
                cues.push_back(Cue::coin);
                if (progress.coins == 40) {
                    ++progress.lives;
                    progress.hearts = 3;
                    cues.push_back(Cue::life);
                }
            } else if (object.kind == ObjectKind::windCrystal) {
                courier.flaps=int(content::maxFlaps)+(triple>0);
                invulnerability=std::max(invulnerability,ticks(900));
                cues.push_back(Cue::magic);
            } else if (object.kind == ObjectKind::gem) {
                progress.score += 300;
                cues.push_back(Cue::gem);
            } else {
                cues.push_back(Cue::magic);
                if (object.name == "shield") shield = true;
                else if (object.name == "swift") swift=ticks(object.parameter);
                else if (object.name == "priority") priority = ticks(object.parameter);
                else if (object.name == "triple") { triple = ticks(object.parameter); courier.flaps = 3; }
                else if (object.name == "magnet") magnet = ticks(object.parameter);
                else if (object.name == "life") { ++progress.lives; progress.hearts = 3; cues.push_back(Cue::life); }
                else if (object.name == "nova") {
                    for (auto& target : entities) {
                        if (target.object.kind == ObjectKind::enemy
                            && std::hypot(target.x - courier.x, target.y - courier.y) < 150) defeat(target);
                    }
                }
            }
        }
        if (status != Status::playing) return;
    }
}

void Campaign::rollBarrels(Input input) {
    if (status != Status::playing) return;
    for (auto& source : entities) {
        if (source.object.kind != ObjectKind::barrelSpawner || --source.timer > 0) continue;
        const auto& object = source.object;
        source.timer = ticks(object.parameter);
        const float speed = object.name == "fast" ? 128.0f : 96.0f;
        barrels.push_back({source.x, source.y - 10, speed * object.secondary, 0, 0, object.name, false});
    }
    for (auto& barrel : barrels) {
        ++barrel.age;
        barrel.x += barrel.vx * dt;
        float y = barrel.y + barrel.vy * dt;
        if (barrel.x < 8 || barrel.x > stage.width - 8) {
            barrel.x = std::clamp(barrel.x, 8.0f, stage.width - 8.0f);
            barrel.vx = -barrel.vx;
        }
        barrel.vy = std::min(420.0f, barrel.vy + content::gravity * dt);
        for (const auto& block : stage.terrain) {
            if (block.decorative || barrel.x < block.x || barrel.x > block.x + block.w) continue;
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
        barrel.y = y;
        if (barrel.age > 960 || y > stage.height + 24) { barrel.removed = true; continue; }
        if (!near(courier, barrel.x, barrel.y, 8, 8)) continue;
        if (dashTime || (courier.vy > 0 && courier.y < barrel.y)) {
            barrel.removed = true;
            cues.push_back(Cue::stomp);
            if (!dashTime) courier.vy = input.jumpHeld ? -298.0f : -205.0f;
        } else {
            const float hazardX = barrel.x;
            const int before = progress.lives;
            hurt(hazardX);
            if (progress.lives != before) break;
        }
    }
    std::erase_if(barrels, [](const RollingBarrel& barrel) { return barrel.removed; });
}

void Campaign::hurt(float x) {
    if (protectedNow()) return;
    invulnerability = ticks(content::hurtIFramesMs);
    cues.push_back(Cue::hurt);
    if (shield) { shield = false; return; }
    progressChanged = true;
    if (--progress.hearts == 0) { loseLife(); return; }
    if (ladder) { ladder = nullptr; waitForLadderRelease = true; }
    courier.vx = std::copysign(content::knockbackX, courier.x - x);
    courier.vy = content::knockbackY;
    courier.grounded = false;
    coyote = 0;
}

void Campaign::loseLife() {
    ++progress.deaths;
    needsSave = true;
    cues.push_back(Cue::defeat);
    if (--progress.lives <= 0) { status = Status::gameOver; return; }
    progress.hearts = 3;
    respawn();
}

void Campaign::continueDelivery() {
    if (status != Status::gameOver) return;
    progress.hearts = progress.lives = 3;
    progress.score = 0;
    status = Status::playing;
    needsSave = true;
    respawn();
}

std::string_view Campaign::hint(bool gamepad) const {
    return activeHint && hintTimer ? (gamepad ? activeHint->alternate : activeHint->name) : std::string_view{};
}

}
