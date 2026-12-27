// All telegraphs share the simulation clock, including pauses and resumes.
struct Flash {
    float x = 0, y = 0;
    unsigned start = 0;
    Campaign::Cue cue{};
    bool nova = false;
};
std::array<Flash,12> flashes{};
unsigned lastFlash = 0, launchTick = 0;
int hurtFrames = 0;
void drawBarrel(const RollingBarrel& barrel, float x, float y) {
    const int style = barrel.variant=="fast" ? 1 : barrel.variant=="armored" ? 2 : barrel.variant=="bouncing" ? 3 : 0;
    if (style==3) {
        fill(x-5,y-13,10,2,gold);
        fill(x-2,y-15,4,2,gold);
    } else if (style==1) {
        const float direction = barrel.vx>0 ? -1.f : 1.f;
        fill(x+direction*14-5,y-4,10,1,cyan);
        fill(x+direction*12-3,y+2,6,1,cyan);
    }
    // A turn covers one circumference. Reversals, falls and pauses keep
    // the same contact point because orientation depends on position.
    const int frame = int(barrel.x * 16.f / (2*8*3.14159265f)) % 16;
    art.draw("rollers",x-10,y-10,20,20,style*16+frame);
}
void groundShade(const Terrain& t, float x, float y, float depth, bool snow) {
    if (depth>32) {
        fill(x,y+26,t.w,depth-26,{25,12,42,45});
        if (depth>68) fill(x,y+64,t.w,depth-64,{20,14,41,61});
        if (depth>105) fill(x,y+100,t.w,depth-100,{12,18,38,89});
    }
    if (!snow) return;
    fill(x,y,t.w,5,{135,198,237,255});
    fill(x,y,t.w,3,{234,252,255,255});
    for (int i=3; i+8<t.w; i+=23) {
        if (x+i < -10 || x+i > width) continue;
        const int drip = (int(t.x)+i)%5;
        fill(x+i,y+3,7,2,{224,246,255,255});
        fill(x+i+2,y+5,3,2+drip,{157,223,247,255});
    }
}
void landingShadow(float camera, float top, const Courier& p) {
    if (campaign->channel() || campaign->isClimbing()) return;
    float ground = p.y+104;
    auto checkTop = [&](float left,float y,float w) {
        if (y>=p.y-.5f && y<ground && p.x>=left && p.x<left+w) ground=y;
    };
    for (const auto& t : campaign->stage.terrain) if (!t.decorative) checkTop(t.x,t.y,t.w);
    for (const auto& e : campaign->entities) {
        if (e.removed) continue;
        const auto k=e.object.kind;
        if (k==ObjectKind::mover || k==ObjectKind::conveyor || k==ObjectKind::fallingPlatform)
            checkTop(e.x-e.object.parameter/2,e.y,e.object.parameter);
    }
    const float depth = ground-p.y;
    if (depth>100) return;
    const auto r = 14-int(depth/14);
    fill(p.x-camera-r,ground-top,2*r,3,{29,20,43,93});
    fill(p.x-camera-r+4,ground-top-1,2*r-8,4,{29,20,43,100});
}
void flash(const Campaign::Event& event) {
    using Cue = Campaign::Cue;
    switch (event.cue) {
    case Cue::dash: case Cue::jump: case Cue::flap:
        launchTick = campaign->progress.ticks;
        if (event.cue == Cue::dash) return;
        break;
    case Cue::coin: case Cue::gem: case Cue::stomp: case Cue::letter: case Cue::unlock:
    case Cue::magic: case Cue::checkpoint: case Cue::block: case Cue::land:
        break;
    default: return;
    }
    flashes[lastFlash++ % flashes.size()] = {event.x,event.y,campaign->progress.ticks,event.cue,
                                             event.cue==Cue::magic && campaign->pickup=="nova"};
}
void drawFlashes(float camera, float top) {
    using Cue = Campaign::Cue;
    for (const auto& f : flashes) {
        const int age = int(campaign->progress.ticks - f.start);
        if (!f.start || age < 0 || age >= 22) continue;
        const float x = f.x - camera, y = f.y - top;
        if (f.cue == Cue::land || f.cue == Cue::jump || f.cue == Cue::flap) {
            // Small puffs travel out from the landing spot. Flaps shed
            // pale streaks that trail downward rather than rising dust.
            if (age >= 13) continue;
            const bool air = f.cue == Cue::flap;
            for (int d : {-1,1}) for (int i=0; i<2; ++i) {
                const float px = x+d*(4+age*(i ? .8f : 1.45f));
                const float py = y-4 + (air ? age*.72f : -age*.38f) + i*2;
                fill(px-2,py,6-age/3,2,air ? cyan : SDL_Color{255,231,177,Uint8(200-14*age)});
            }
            continue;
        }
        if (f.cue == Cue::coin) {
            if (age < 12) {
                const float cy = y - age*.9f;
                const int r = 1 + std::min(age,11-age)/2;
                fill(x-r,cy,r*2+1,1,gold);
                fill(x,cy-r,1,r*2+1,paper);
                fill(x+6,cy+4,2,2,gold);
            }
            continue;
        }
        if (f.nova) {
            const auto radius = 150.f * (1.f - std::pow(1.f-age/22.f, 3.f));
            for (int i=0; i<32; ++i) {
                const auto angle = i*.19635f;
                const auto nx=x+radius*std::cos(angle), ny=y+radius*std::sin(angle);
                fill(nx-2,ny,5,2,{255,226,118,Uint8(252-age*11)});
                fill(nx,ny-2,1,6,{255,253,213,Uint8(252-age*11)});
            }
        }
        const bool hit = f.cue==Cue::stomp || f.cue==Cue::unlock;
        if (hit) art.draw("energy_smack", x-18,y-29,36,54,age*16/22);
        const auto light = f.cue==Cue::block || f.cue==Cue::gem ? cyan :
                           f.cue==Cue::checkpoint ? mint : gold;
        for (int i=0; i<6; ++i) {
            const auto at=i*1.0472f+age*.02f;
            const auto cx=x+(age+9)*std::cos(at), cy=y+(age*.65f+10)*std::sin(at)-age*.58f;
            fill(cx-1,cy,3,age<14?2:1,light);
            if (age<13) fill(cx,cy-2,1,6,paper);
        }
    }
}
void drawSpark(const Spark& spark, float camera, float top) {
    const float x=spark.x-camera, y=spark.y-top;
    if (x < -18 || x > width+18 || y < -18 || y > height+18) return;
    for (int i=1; i<4 && i<spark.age; ++i)
        fill(x-i*spark.vx/35-2, y-i*spark.vy/35-2, 4, 4, {255,125,85,Uint8(225-i*51)});
    const auto flare = spark.age/5%2;
    fill(x-5,y-3,11,7,{156,35,83,255});
    fill(x-3,y-5,7,11,{156,35,83,255});
    fill(x-4,y-2,9,5,gold);
    fill(x-2,y-4,5,9,gold);
    fill(x-3+flare,y-1,7-2*flare,3,paper);
    fill(x-1,y-3-flare,3,7+2*flare,paper);
}
void targetArrow(float x, float y, SDL_Color color) {
    y += int(campaign->progress.ticks / 14) % 2 * 2;
    for (int i = 0; i < 4; ++i) {
        fill(x-8+2*i, y+2*i-1, 17-4*i, 4, ink);
        fill(x-6+2*i, y+2*i, 13-4*i, 2, color);
    }
}
// The opening itself often contains a gem or acorns. Keep the correction
// next to the waiting courier, with space between it and the HUD.
void gateArrow(float x, float feet) {
    const int dir = campaign->gateHint()==Campaign::GateHint::rise ? -1 : 1;
    const float y = std::clamp(feet-13+dir*(28+int(campaign->progress.ticks/9%2)*2),68.f,height-13.f);
    for (int border : {2,0}) {
        const auto color = border ? ink : gold;
        fill(x-2-border,y-dir*4-4-border,5+2*border,9+2*border,color);
        for (int i=0;i<4;++i)
            fill(x-7+2*i-border,y+dir*2*i-border,15-4*i+2*border,2+2*border,color);
    }
}
void envelope(float x, float y) {
    fill(x-13, y-9, 26, 19, ink);
    fill(x-11, y-7, 22, 15, gold);
    fill(x-11, y-7, 22, 3, cream);
    for (int i = 0; i < 5; ++i) {
        fill(x-11+2*i, y-6+i, 22-4*i, 2, {154,74,50,255});
        fill(x-10+2*i, y-7+i, 20-4*i, 2, paper);
    }
    fill(x-3, y-2, 6, 6, {200,58,66,255});
    fill(x-2, y-1, 2, 2, cream);
}
void drawRecipient(const Entity& door, float doorX, float floorY) {
    const auto& s = campaign->stage;
    if (s.resident < 0 || !campaign->exitReady()) return;
    const auto& p = campaign->courier;
    const unsigned tick = campaign->progress.ticks;
    const bool onLeft = door.x < s.width/2;
    const bool close = std::abs(p.x-door.x)<124 && std::abs(p.y-door.y)<50;
    const auto x = doorX + (onLeft ? -34 : 34);
    const auto pose = close && tick%36 < 24 ? 2 : tick%139 < 9 ? 1 : 0;
    const int lift = close && tick%36 < 12 ? 3-std::abs(6-int(tick%36))/2 : 0;
    fill(x-10,floorY-1,21,3,{46,27,53,135});
    art.draw("residents",x-16,floorY-29-lift,32,32,s.resident+pose,onLeft);
    if (screen != Screen::play || recovering || !close || x < 8 || x > width-8 || floorY < 156 || floorY > 354) return;
    // The greeting stays over the porch, outside the movement lane.
    const float w = 16+8*s.greeting.size();
    const auto left = std::clamp(x-w/2,7.f,width-w-7.f);
    const auto y = floorY-78;
    fill(left-2,y-2,w+4,22,ink);
    fill(left,y,w,18,paper);
    for (int i=0; i<4; ++i) {
        fill(x-5+i,y+18+2*i,11-2*i,4,ink);
        fill(x-3+i,y+17+2*i,7-2*i,2,paper);
    }
    text(s.greeting,left+w/2,y+5,ink,1,true);
}
void drawEnemy(const Entity& e, float x, float y, float top) {
    const auto& o = e.object;
    const auto key = o.alternate;
    const auto tick = campaign->progress.ticks;
    const auto kind = o.name;
    const bool charge = kind == "drake" || kind == "diver";
    if (e.timer > 0 && charge) {
        const float speed = e.chargeSpeed();
        for (int i=12; i<=int(speed*Entity::chargeTicks); i+=12) {
            const float lane = e.chargeY(i/speed) - 9;
            if (campaign->blockedShot(e.x+e.facing*i,lane,8)) break;
            fill(x+e.facing*i-3,lane-top-1,7,4,ink);
            fill(x+e.facing*i-2,lane-top,5,2,gold);
        }
    }
    if (e.timer > 0 && kind == "wisp") {
        const float dx = e.targetX-e.x, dy = e.targetY-(e.y-20);
        const float range = std::max(1.f,std::hypot(dx,dy));
        for (float i=14; i<=std::min(172.f,range+32); i+=11) {
            const float sx = dx*i/range, sy = dy*i/range-20;
            if (campaign->blockedShot(e.x+sx,e.y+sy)) break;
            fill(x+sx-2,y+sy-2,5,5,ink);
            fill(x+sx-1,y+sy-1,3,3,e.timer>10 ? gold : paper);
        }
    }
    SDL_Color tint{255,255,255,255};
    if (kind == "stormbee") tint = {154,205,255,255};
    if (kind == "crawler") tint = {255,146,115,255};
    if (kind == "diver") tint = {255,172,108,255};
    if (e.hitDelay && e.hitDelay % 8 >= 4) tint.a = 135;
    const bool colored = tint.r != 255 || tint.g != 255 || tint.b != 255 || tint.a != 255;
    if (colored) art.tint(key,tint);
    const bool facesRight = key == "bird" || key == "wisp";
    const float scale = kind == "wisp" ? .7f : kind == "plant" ? .85f : 1.f;
    art.sprite(key, x, y, tick / (charge || key == "bird" || key == "bee" ? 5 : 7),
               (e.facing > 0) != facesRight, scale);
    if (colored) art.tint(key,{255,255,255,255});
    if (kind == "stormbee" || kind == "diver") {
        for (int i = 0; i < 2; ++i) fill(x - e.facing * (14+i*3) - 3, y - 12 - 5*i, 6, 2, kind == "diver" ? gold : cyan);
    }
    const int hp = kind == "gator" ? 3 : kind == "wisp" || kind == "drake" ? 2 : 0;
    if (hp) {
        fill(x-hp*4-1,y-46,hp*8+2,6,ink);
        for (int i=0; i<hp; ++i) fill(x-hp*4+1+i*8,y-45,6,4, i<hp-e.hits ? gold : faded);
    }
    if (e.timer > 0 && (charge || kind == "wisp")) {
        const float at = y - (hp ? 62 : 44);
        fill(x-7,at,14,14,{163,40,51,255});
        text("!", x, at+3, cream, 1, true);
        const int duration = kind=="drake" ? 46 : 32;
        fill(x-7,at+13,14,2,ink);
        fill(x-7,at+13,14*(duration-e.timer)/float(duration),2,gold);
    }
}
void drawGate(const Entity& e, float x, float y) {
    const float size = e.object.parameter, left = x-size/2, end = y+e.object.secondary;
    fill(left, y, size, e.object.secondary, ink);
    fill(left+4, y, size-8, e.object.secondary, {78,65,91,255});
    for (float at=y; at<end-4; at+=17) {
        if (at < -16 || at > height) continue;
        fill(left+2, at, size-4, 3, {143,116,100,255});
        fill(left+5, at+2, 3, 3, gold);
        fill(left+size-8, at+2, 3, 3, gold);
    }
    art.draw("switch_off", x-13, end-41, 26, 26);
}
void drawWeather(const Object& o, float x, float y) {
    const auto tick = campaign->progress.ticks;
    const auto phase = weatherPhase(o,tick);
    const bool steam = o.kind == ObjectKind::steam;
    const float w=o.speed, h=weatherHeight(o);
    const auto light = steam ? cyan : gold;
    fill(x-w/2-3, y-3, w+6, 7, ink);
    fill(x-w/2, y-2, w, 3, light);
    if (phase == WeatherPhase::idle) return;
    if (phase == WeatherPhase::warning) {
        fill(x-w/2, y-h, w, h, {255,180,98,63});
        for (int i=0; i<h; i+=9) {
            fill(x-w/2, y-h+i, 2, 5, gold);
            fill(x+w/2-2, y-h+i, 2, 5, gold);
        }
        fill(x-7,y-h-12,14,14,{155,39,60,255});
        text("!",x,y-h-9,paper,1,true);
    } else {
        fill(x-w/2, y-h, w, h, steam ? SDL_Color{168,238,255,162} : SDL_Color{255,181,51,192});
        if (steam) {
            for (int i=0; i<6; ++i) {
                const float at = y-4-std::fmod(i*13.f+tick*2,h-4);
                fill(x+(i%2 ? -2 : -8),at,9,5,paper);
            }
        } else {
            for (int j=0; j<int(h); j+=4) {
                // Ticks are unsigned. Subtract on a signed phase so the
                // left half of the bolt stays inside the warning column.
                const int step = int((j/4 + tick/4) % 6) - 3;
                const float offset = step * w / 12;
                fill(x+offset-w/6, y-4-j, w/3, 4, paper);
            }
        }
    }
}
void drawBaron(float camera, float top) {
    const auto& b = campaign->baron;
    if (!b.active()) return;
    const float x=b.x-camera, y=b.y-top;
    const auto tick = campaign->progress.ticks;
    const bool warning = b.state == Baron::State::warning;
    const bool attacking = b.state == Baron::State::attack;
    const bool fire = b.attack == Baron::Attack::flame;
    const bool sweep = b.attack == Baron::Attack::sweep;
    const auto key = attacking && fire ? "boss_breath_sheet" : attacking && sweep ? "boss_tail_sheet" : "boss_idle_sheet";
    if (warning && (fire || sweep)) {
        const float left = x - (b.facing < 0 ? 184 : 0);
        fill(left-(sweep && b.facing>0 ? 26 : 0),y-(fire?9:34),fire?184:210,fire?18:34,{237,103,53,92});
        for (int i=0; i<8; ++i) {
            const float step = x+b.facing*(14+22*i);
            fill(step-6, y-(fire?7:22), 13, 13, ink);
            text(b.facing > 0 ? ">" : "<",step,y-(fire?4:19),gold,1,true);
        }
    }
    if (warning && !fire && !sweep) {
        for (int angle=-1; angle<=1; ++angle)
            for (int i=1; i<=6; ++i)
                fill(x+b.facing*i*17-2, y-18+(64+48*angle)*i*.13f, 5, 3, gold);
    }
    if (attacking && fire) {
        const float left = x-(b.facing<0?184:0);
        fill(left, y-9, 184, 18, {219,56,45,237});
        fill(left, y-5, 184, 10, gold);
        for (int i=0; i<8; ++i) art.draw("fireball",left+i*22,y-14,26,29,tick/4+i,b.facing<0);
    }
    if (b.vulnerable()) {
        for (int j=0; j<8; ++j) {
            const float a = tick*.037f + j*.7854f;
            const float sx = x+39*std::cos(a), sy = y-22+21*std::sin(a);
            fill(sx-3,sy,7,2,gold);
            fill(sx,sy-3,1,8,paper);
        }
        fill(x-34,y-3,68,4,gold);
        targetArrow(x,y-58,gold);
        art.tint(key, {255,221,116,255});
    }
    // The sheets have a large transparent area around the dragon's body.
    art.draw(key,x-(b.facing>0?97:111),y-64,208,64,tick/6,b.facing>0);
    if (b.vulnerable()) art.tint(key, {255,255,255,255});
}
