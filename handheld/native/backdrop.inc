float viewTop = 0, previousTop = 0;
void followCourier(bool snap) {
    const auto& s = campaign->stage;
    const auto& p = campaign->courier;
    const float limit = std::max(-26.f, s.height - float(height) + 15);
    previousTop = viewTop;
    // Trails have a quiet zone for ordinary jumps. Keep the full gate
    // opening visible in flight, and look down the shaft on a descent.
    float target = viewTop;
    if (snap) target = p.y - 278;
    if (s.route != Route::trail) target = p.y - (s.route == Route::descent ? 150.f : 225.f);
    if (campaign->channel()) target = campaign->channel()->bottom - 316;
    else if (s.route == Route::trail) target = std::clamp(target, p.y - 288, p.y - 113);
    target = std::clamp(target,-60.f,limit);
    if (snap) previousTop = viewTop = target;
    else {
        const float by = std::max(2.f, std::abs(target - viewTop) * .15f);
        viewTop += std::clamp(target - viewTop, -by, by);
        if (p.y <= s.height) viewTop = std::clamp(viewTop, p.y - 315, p.y - 85);
    }
}

void backdrop(float camera, float top) {
    const auto* stage = campaign ? &campaign->stage : screen == Screen::map ? &content::stages[selectedStage] : nullptr;
    const auto& sky = content::chapters[stage ? stage->chapter-1 : 0];
    const bool tower = stage && stage->route != Route::trail;
    const float ascent = tower ? std::clamp(1.f - top / std::max(1.f, float(stage->height-height)),0.f,1.f) : 0;
    // Snap one origin for the whole layer. Rounding at both edges of a
    // negative half-pixel is enough to expose a bright vertical seam.
#ifdef BARRELWING_SDL2
    size_t layerNumber = 0;
#endif
    auto layer = [&](std::string_view key, float rate, float y, SDL_Color tint, int span = 288, int depth = 376) {
        art.tint(key,tint);
#ifdef BARRELWING_SDL2
        // Barrel Bridge's sunrise changes continuously during the climb.
        const bool sunrise = stage && stage->id==2 && key=="bg_forest_clouds";
        auto* cached = sunrise ? nullptr : art.skyTile(layerNumber,key,tint,span,depth);
        ++layerNumber;
#endif
        for (int x = layerX(camera*rate,0,span); x < width; x += span) {
#ifdef BARRELWING_SDL2
            if (cached) {
                const SDL_Rect to{x,int(std::round(y)),span,depth};
                SDL_RenderCopy(renderer,cached,nullptr,&to);
                continue;
            }
#endif
            art.draw(key,x,y,span,depth);
        }
    };
    if (stage && stage->theme == "factory") {
        layer("bg_factory_mid",.09f,-24+24*ascent,rgb(sky.tint),640,384);
        layer("bg_factory_sky",.28f,-58+58*ascent,rgb(sky.tint,163),752,423);
        fill(0,0,width,height,{20,15,40,55});
        // Distant windows at different heights on the climb.
        const int offset = int(std::round(camera*.18f));
        for (int i=0; i<5; ++i) {
            const float x=i*144-offset%144;
            const float y=102 + ((offset/144+i+1)%3)*52 + 58*ascent;
            fill(x,y,36,39,{37,25,47,120});
            for (int j=0; j<3; ++j) fill(x+4+j*10,y+5,8,25,rgb(sky.light,78));
        }
        // Meshed wheels sit well behind the playfield. Both have twelve
        // teeth so they turn in opposite directions at the same rate.
        const int frame = campaign ? campaign->progress.ticks / 5 % 12 : 0;
        art.tint("flywheel", rgb(sky.tint,154));
        for (int i=0; i<3; ++i) {
            const float x = layerX(camera*.24f,i,372) + 59;
            const float y = 88 + 73*ascent + (stage->id % 2)*67;
            fill(x-7,0,14,y+9,{26,19,44,121});
            fill(x-5,0,2,y,{133,89,101,95});
            art.draw("flywheel",x-56,y-56,112,112,frame);
            art.draw("flywheel",x+42,y-5,72,72,11-frame);
        }
    } else if (stage && stage->theme == "storm") {
        layer("bg_storm_sky",.05f,0,rgb(sky.tint),288,360);
        layer("bg_clouds",.1f,27+35*ascent,rgb(sky.light,77),592,183);
        layer("bg_storm_mid",.24f,-23+23*ascent,rgb(sky.tint,184),616,386);
        layer("bg_storm_trees",.38f,-10+10*ascent,{157,147,196,160});
        fill(0,0,width,height,{23,19,63,52});
    } else if (sky.grove) {
        layer("bg_forest_sky",.055f,0,rgb(sky.tint),288,360);
        layer("bg_forest_mountains",.1f,-54+54*ascent,rgb(sky.tint,61));
        layer("bg_forest_mid",.25f,-26+26*ascent,rgb(sky.tint,215),616,386);
        // Cool light in the marsh and sunken gardens. The foreground
        // remains warm so the courier stays visible against the trees.
        fill(0,0,width,height,sky.weather=="rain" ? SDL_Color{31,64,122,149} :
            sky.weather=="stars" ? SDL_Color{17,99,97,124} : SDL_Color{42,29,84,75});
        // A cool valley behind the lower slopes helps the gap stand out
        // against brown soil even in the warmest chapter palettes.
        for (int band=0; band<6; ++band)
            fill(0,204+26*band,width,26,{40,86,118,Uint8(13+band*16)});
    } else {
        layer("bg_forest_clouds", .06f,-16+16*ascent, stage && stage->id == 2 ?
            SDL_Color{255,Uint8(179+50*ascent),Uint8(138+66*ascent),255} : rgb(sky.tint));
        layer("bg_forest_mountains", .14f,-51+48*ascent,
            sky.weather=="snow" ? SDL_Color{175,237,255,202} : SDL_Color{160,209,229,164});
        layer("bg_forest_trees", .38f,-58+58*ascent, tower ?
            SDL_Color{143,140,133,255} : SDL_Color{130,155,157,255});
        fill(0,318+58*ascent,width,42,tower ? SDL_Color{0,44,67,255} : SDL_Color{0,49,78,255});
        if (sky.weather=="snow") fill(0,0,width,height,{164,210,254,58});
        if (sky.weather=="stars") fill(0,0,width,height,{46,21,97,75});
    }
    if (!campaign || (stage->chapter == 1 && stage->theme == "forest")) return;
    const float time = campaign->progress.ticks % 21600 / 60.f;
    const bool rain = sky.weather == "rain", stars = sky.weather == "stars", sparks = sky.weather == "sparks";
    for (int i = 0; i < (rain ? 38 : 22); ++i) {
        const float speed = rain ? 162.f : stars ? 0.f : sparks ? -23.f : sky.weather == "snow" ? 20.f : 14.f;
        const float x = std::fmod(50000 + 173*i - camera*.29f + (stars ? 0 : std::sin(time+i)*14), 500) - 8;
        const float y = std::fmod(9700 + 89*i - top*.18f + time*speed, 366);
        const auto color = rgb(sky.light, stars ? Uint8(136+96*std::cos(time*2+i)) : 160);
        fill(x,y, rain ? 1 : 3, rain ? 8 : 2, color);
        if (stars && i%3 == 0) fill(x+1,y-2,1,6,color);
        if (rain) fill(x+1,y-4,1,5,color);
    }
}
