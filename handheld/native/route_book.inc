// Campaign pages for the 480x360 display. UI indices always refer to story
// order. Persistent IDs (including Postroot's 19) never double as indices.
static constexpr int stageCount = std::size(content::stages);
static constexpr int chapterCount = std::size(content::chapters);
static constexpr auto ink = SDL_Color{22, 28, 49, 255};
static constexpr auto mint = SDL_Color{161, 249, 174, 255};
static constexpr auto faded = SDL_Color{153, 163, 190, 255};
static constexpr auto paper = SDL_Color{255, 247, 220, 255};
int selectedStage = 0, lockedTicks = 0, finaleTick = 0;
bool previousX = false, previousY = false, replacing = false, scoreRecord = false;

static SDL_Color rgb(unsigned value, Uint8 opacity = 255) {
    return {Uint8(value >> 16), Uint8(value >> 8), Uint8(value), opacity};
}
static std::string digits2(unsigned number) {
    return (number < 10 ? "0" : "") + std::to_string(number);
}
static std::string timeLabel(unsigned ticks) {
    if (!ticks) return "--:--";
    return std::to_string(ticks / 3600) + ":" + digits2(ticks / 60 % 60);
}
static std::string routeName(const StageData& stage) {
    if (stage.bossPhase) return "BARON";
    if (stage.route == Route::climb) return "CLIMB";
    if (stage.route == Route::descent) return "DESCENT";
    if (stage.route == Route::post) return "MAIL HUNT";
    return stage.channels.empty() ? "TRAIL" : "FLIGHT";
}
void caption(std::string_view words, int y, SDL_Color color = cream, size_t wrap = 51) {
    const size_t split = words.size() > wrap ? words.rfind(' ', wrap) : std::string_view::npos;
    text(words.substr(0, split), 240, y, color, 1, true);
    if (split != std::string_view::npos) text(words.substr(split + 1), 240, y + 13, color, 1, true);
}
int frontier() { return std::min(stageCount - 1, profile().cleared()); }
void routeBook(int index) {
    campaign.reset();
    selectedStage = index;
    previousX = previousY = replacing = false;
    previousAxis = lockedTicks = 0;
    audio.track("title");
    open(Screen::map);
}
void chooseDelivery() {
    if (!profile().run) { routeBook(frontier()); return; }
    selectedStage = stageIndex(profile().run->stageId);
    replacing = false;
    open(Screen::delivery);
}
void mapStep(const Buttons& keys) {
    const int page = int(keys.altHit && !previousY) - int((keys.hit && !previousX && !keys.altHit) || keys.dash);
    previousX = keys.hit;
    previousY = keys.altHit;
    const int delta = horizontalStep(keys) + 4 * (int(keys.down) - int(keys.up)) + content::perChapter * page;
    if (lockedTicks) --lockedTicks;
    if (delta || keys.pause) {
        selectedStage = keys.pause ? frontier() : std::clamp(selectedStage + delta, 0, stageCount - 1);
        lockedTicks = 0;
    }
    if (keys.back) {
        if (profile().run) chooseDelivery();
        else open(Screen::profiles, journal.save.selected);
    } else if (keys.confirm) {
        const int id = content::stages[selectedStage].id;
        if (selectedStage > frontier()) { lockedTicks = 75; audio.play(Campaign::Cue::crack); }
        else if (!profile().run) begin(Snapshot{.stageId = id});
        else if (profile().run->stageId == id) begin(*profile().run);
        else { replacing = true; open(Screen::restart); }
    }
}

void drawGems(int x, int y, unsigned mask) {
    for (int i = 0; i < 3; ++i) {
        const int center = x + 13 * i;
        if (mask & (1u << i)) art.draw("gem_blue", center - 7, y - 7, 14, 14);
        else {
            fill(center - 3, y - 1, 7, 3, faded);
            fill(center - 1, y - 3, 3, 7, faded);
            fill(center - 1, y - 1, 3, 3, ink);
        }
    }
}
void drawMap() {
    const auto& stage = content::stages[selectedStage];
    const auto& chapter = content::chapters[stage.chapter - 1];
    const auto light = rgb(chapter.light);
    const int page = (stage.chapter - 1) * content::perChapter;
    const auto& player = profile();
    const int complete = player.cleared();
    const bool locked = selectedStage > complete;
    const auto mark = player.awards(stage.id);
    panel(10, 7, 460, 346);
    text("CHAPTER " + digits2(stage.chapter) + " / " + std::to_string(chapterCount), 26, 17, light);
    text(std::to_string(complete) + "/" + std::to_string(stageCount), 285, 20, cream);
    art.draw("gem_blue", 361, 14, 18, 18);
    text(std::to_string(player.gemTotal()) + "/" + std::to_string(stageCount * 3), 384, 20, cyan);
    text(chapter.name, 240, 39, paper, 2, true);
    const int done = std::clamp(complete-page,0,content::perChapter);
    stamp(stage.chapter, player, 30, 28, done!=content::perChapter);
    text(std::to_string(done)+"/12",430,43,done==content::perChapter ? mint : faded,1,true);
    for (int row = 0; row < 3; ++row) {
        const int start = page + row * 4, y = 68 + 45 * row;
        const auto& district = content::stages[start];
        const auto color = row == 0 ? mint : row == 1 ? gold : cyan;
        const bool focused = selectedStage >= start && selectedStage < start + 4;
        if (focused) fill(18, y, 444, 40, {44, 59, 83, 255});
        fill(23, y + 3, 3, 33, focused ? color : faded);
        text(district.district, 34, y + 8, focused ? color : cream);
        int count = 0;
        for (int i = 0; i < 4; ++i) count += std::popcount(player.awards(content::stages[start+i].id).gems);
        art.draw("gem_blue", 31, y + 18, 17, 17);
        text(std::to_string(count) + "/12", 51, y + 23, cyan);
        for (int col = 0; col < 4; ++col) {
            const int index = start + col, x = 184 + col * 69;
            const auto& stop = content::stages[index];
            const bool selected = index == selectedStage, done = index < complete, open = index <= complete;
            const bool saved = player.run && player.run->stageId == stop.id;
            if (col < 3) fill(x + 57, y + 19, 15, 2, done ? mint : faded);
            fill(x, y + 1, 62, 38, selected ? gold : done ? rgb(0x469591) : open ? cyan : rgb(0x434e6e));
            fill(x + 2, y + 3, 58, 34, selected ? rgb(0x63472d) : open ? rgb(0x21394d) : ink);
            text(std::to_string(index + 1), x + 31, y + 8, selected ? gold : open ? paper : faded, 1, true);
            if (done) drawGems(x + 18, y + 26, player.awards(stop.id).gems);
            else if (open) text(saved ? "SAVED" : "NEXT", x + 31, y + 23, selected ? gold : cyan, 1, true);
            else {
                fill(x + 28, y + 20, 7, 7, faded);
                fill(x + 30, y + 22, 3, 3, ink);
                fill(x + 26, y + 24, 11, 7, faded);
                fill(x + 30, y + 26, 3, 3, ink);
            }
            if (saved && done) art.draw("flag_b", x + 45, y + 3, 14, 14);
        }
    }
    fill(22, 204, 436, 1, light);
    text(stage.title, 240, 214, gold, 2, true);
    caption(stage.intro, 238);
    if (locked) {
        text(lockedTicks ? "FINISH DELIVERY " + std::to_string(complete + 1) + " FIRST" :
            padLabels() ? "LOCKED    /    START TO FIND YOUR NEXT DELIVERY" : "LOCKED    /    P TO FIND YOUR NEXT DELIVERY", 240, 275, lockedTicks ? gold : faded, 1, true);
    } else {
        text(routeName(stage) + "   BEST " + timeLabel(mark.time) + "   PAR " + timeLabel(stage.par * 60), 240, 268, cyan, 1, true);
        text("CLEAN", 62, 284, mark.clean ? mint : faded);
        text("SCORE " + (player.best(stage.id) ? std::to_string(player.best(stage.id)) : "-"), 240, 284, cream, 1, true);
        text("EXPRESS", 364, 284, mark.express ? gold : faded);
    }
    text(padLabels() ? "D-PAD MOVE   X / Y CHAPTER   START NEXT" : "ARROWS MOVE   J / K CHAPTER   P NEXT", 240, 309, cyan, 1, true);
    text(padLabels() ? "A PLAY    B BACK" : "ENTER PLAY    ESC BACK", 240, 330, gold, 1, true);
}
void drawResume() {
    const auto& r = *profile().run;
    const auto& level = content::stages[stageIndex(r.stageId)];
    panel(27, 31, 426, 298);
    text("PLAYER " + std::to_string(journal.save.selected + 1) + "    /    CHAPTER " + std::to_string(level.chapter), 240, 54, cyan, 1, true);
    text(level.title, 240, 80, gold, 2, true);
    text((r.checkpoint ? "AT FLAG" : "AT START") + std::string("   LIVES ") + std::to_string(r.lives) +
        "   ACORNS " + std::to_string(r.coins), 240, 114, cream, 1, true);
    menu(151, {"RESUME DELIVERY", "RESTART DELIVERY", "CHOOSE STAGE", "PROFILES"});
    text(padLabels() ? "A SELECT    B PROFILES" : "ENTER SELECT    ESC PROFILES", 240, 299, cyan, 1, true);
}
std::string_view routeTip() const {
    const auto& game = *campaign;
    if (game.baron.active())
        return "Dodge the attack. When you see the gold arrow, dash into the Baron or land on his head.";
    if (game.channel())
        return "Tap to rise, then let Pip drift down. Line up with the gap and the wind will carry you through.";
    if (game.stage.route == Route::post)
        return game.lettersLeft() ? "Find all three gold letters. Follow MAIL in the top bar, then climb back down to the door." :
            "You have all three letters! Climb down to the door on the bottom floor.";
    if (game.stage.route == Route::climb)
        return "Press Up at a ladder. Jump off to dodge a barrel. Dash through wood and hop over iron.";
    if (game.stage.route == Route::descent)
        return "Follow the gaps in each floor to the bottom. Use a flap to slow a long fall.";
    for (const auto& e : game.entities) {
        if (e.removed || std::abs(e.x-game.courier.x)>205) continue;
        if (e.object.kind == ObjectKind::lever)
            return "Touch the glowing lantern to open the gate. Press Down to drop through wooden planks.";
        if (e.object.kind == ObjectKind::steam || e.object.kind == ObjectKind::lightning)
            return "Wait for the blast to fade. A green coat lets you pass through steam and lightning.";
    }
    return "Hold jump for height. Tap again to flap. Land to refill flaps. Get 40 acorns for a life.";
}
void drawPause() {
    const auto& s = campaign->stage;
    panel(26,23,428,314);
    text("PAUSED",240,43,gold,2,true);
    text("CHAPTER " + digits2(s.chapter) + "    " + std::string(s.title),240,77,cream,1,true);
    text("TIME " + timeLabel(campaign->progress.ticks) + "    PAR " + timeLabel(s.par*60),240,95,cyan,1,true);
    menu(120, {"RESUME", "SAVE TO MAIN MENU", "SAVE AND EXIT"});
    text(saveSummary(journal.save.selected),240,226,cream,1,true);
    text(padLabels() ? "A JUMP / FLAP    B DASH    DOWN DROP" : "SPACE JUMP / FLAP    J DASH    DOWN DROP",240,252,gold,1,true);
    fill(44,274,392,1,faded);
    caption(routeTip(),289,cyan,49);
}
void drawReport() {
    const bool cleared = screen == Screen::results;
    const auto& stage = campaign->stage;
    const auto& r = campaign->progress;
    const int index = stageIndex(stage.id);
    const bool chapterEnd = (index + 1) % content::perChapter == 0;
    panel(16, 17, 448, 326);
    text(!cleared ? "OUT OF LIVES" : chapterEnd ? "CHAPTER COMPLETE" : "DELIVERY COMPLETE", 240, 37, gold, 2, true);
    if (cleared && chapterEnd) stamp(stage.chapter,profile(),43,24);
    else if (cleared && stage.resident>=0) envelope(63,44);
    if (cleared && stage.resident>=0) {
        const int pose = finaleTick%100<46 ? 2 : finaleTick%100<54 ? 1 : 0;
        art.draw("residents",393,22,48,48,stage.resident+pose);
    }
    text(stage.title, 240, 68, cream, 1, true);
    if (cleared) {
        text((scoreRecord ? "NEW BEST " : "SCORE ") + std::to_string(r.score), 240, 86, scoreRecord ? mint : gold, 2, true);
        text("TIME " + timeLabel(r.ticks) + "    PAR " + timeLabel(stage.par * 60) + "    ACORNS " + std::to_string(r.coins), 240, 117, cream, 1, true);
        text("CLEAN", 83, 141, !r.deaths && !r.damage ? mint : faded);
        drawGems(227, 144, campaign->gemMask());
        text("EXPRESS", 338, 141, !r.deaths && r.ticks <= unsigned(stage.par * 60) ? gold : faded);
        if (!stage.delivery.empty()) {
            text(stage.delivery, 240, 162, paper, 1, true);
            text(stage.arrival, 240, 178, cyan, 1, true);
        } else caption("Clean = no damage    Express = beat par in one life", 168, cyan);
        if (chapterEnd) text((profile().goldStamp(stage.chapter) ? "GOLD STAMP" : "STAMP EARNED") +
            (hasNext() ? "   /   NEXT  " + std::string(content::chapters[stage.chapter].name) : std::string("   /   HOME AT LAST")),
            240, 197, gold, 1, true);
        else if (hasNext()) text("NEXT   " + std::string(content::stages[index+1].title),240,197,gold,1,true);
    } else {
        art.draw("pip", 211, 78, 57, 45, content::pip_idle.first);
        text(r.checkpoint ? "Try again from the flag." : "Try again from the start.", 240, 140, cream, 1, true);
        caption("Keep your gems and progress with three fresh lives. Your score starts over.", 166, cyan);
    }
    if (resultDelay) text(resultDelay == 1 ? "RELEASE BUTTONS" : "DELIVERY REPORT", 240, 255, cyan, 1, true);
    else if (hasNext()) menu(225, {chapterEnd ? "NEXT CHAPTER" : "NEXT DELIVERY", "REPLAY", "CHOOSE STAGE"});
    else menu(225, {cleared ? "REPLAY" : "CONTINUE", "CHOOSE STAGE"});
}
void drawEnding() {
    const auto& p = profile();
    int clean = 0, express = 0;
    for (const auto& entry : p.stamps) {
        clean += entry.second.clean;
        express += entry.second.express;
    }
    panel(20, 18, 440, 324);
    text("WELCOME HOME!", 240, 38, gold, 3, true);
    text("The Sky Seed blooms. The mail is home.", 240, 84, cream, 1, true);
    for (int i = 0; i < 5; ++i) {
        const float y = std::max(0.f, 8 * std::sin(.09f * finaleTick + i * 1.6f));
        art.draw(Brawl::roster[i].sprite, 65 + i * 73, 111 - y, 65, 51, finaleTick / 7 % 6);
    }
    art.tile("forest_top", 51, 151, 378, 19);
    text(std::to_string(p.cleared()) + " DELIVERIES", 240, 187, mint, 2, true);
    text(std::to_string(p.gemTotal()) + " / " + std::to_string(stageCount * 3) + " GEMS", 240, 219, cyan, 1, true);
    text("CLEAN " + std::to_string(clean) + "    EXPRESS " + std::to_string(express), 240, 242, gold, 1, true);
    text("Thank you for flying with Pip!", 240, 274, cream, 1, true);
    if (!resultDelay) text(padLabels() ? "A CONTINUE" : "ENTER CONTINUE", 240, 311, gold, 1, true);
}
