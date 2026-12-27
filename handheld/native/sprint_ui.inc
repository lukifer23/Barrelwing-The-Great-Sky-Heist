// Part of Game. All modes share its controls, profile journal, art and audio.
std::optional<Sprint> sprint;
int mode=0, cursor=0, previousAxis=0;
std::array<int,6> digits{};
bool invalidCode=false, newBest=false;

std::string enteredCode() const {
    std::string value;
    for(int d:digits) value+=barrelwing::challenge_alphabet()[d];
    return value;
}
unsigned familyKey() const { return sprint->seed*2+sprint->category; }
int sprintBest() {
    if(sprint->practice) return 0;
    return sprint->family ? profile().courseBest(familyKey()) : profile().sprintBest[sprint->category];
}
void ready(uint32_t seed,int cls,bool practice,bool family) {
    sprint.emplace(seed,cls,practice,family);
    newBest=false;
    open(Screen::ready);
}
void modeMenu() {
    bout.reset();
    sprint.reset();
    campaign.reset();
    audio.track("title");
    open(Screen::title,mode);
}
void endSprint() {
    const auto& s=*sprint;
    if(!s.practice && s.passes && s.score>sprintBest()) {
        if(s.family) profile().recordCourse(familyKey(),s.score);
        else profile().sprintBest[s.category]=s.score;
        journal.enqueue();
        newBest=true;
    }
    audio.track("title");
    open(Screen::report);
}
void sprintStep(const Buttons& k) {
    switch(screen) {
    case Screen::classes:
        select(k,4);
        if(k.back) open(Screen::profiles,journal.save.selected);
        else if(k.confirm && choice==3) modeMenu();
        else if(k.confirm) {
            const auto seed=uint32_t(SDL_GetPerformanceCounter()^(journal.save.revision*2654435761u))&0xfffff;
            ready(seed,choice==1,choice==2,false);
        }
        break;
    case Screen::code: {
        cursor=(cursor+6+horizontalStep(k))%6;
        if(k.up || k.down) {
            digits[cursor]=(digits[cursor]+32+int(k.up)-int(k.down))%32;
            invalidCode=false;
        }
        if(k.back) open(Screen::profiles,journal.save.selected);
        else if(k.confirm) {
            barrelwing::challenge value;
            invalidCode=!barrelwing::decode_challenge(enteredCode().c_str(),value);
            if(!invalidCode) ready(value.seed,value.sprint_class,false,true);
        }
        break;
    }
    case Screen::ready:
        if(k.back) open(sprint->family?Screen::code:Screen::classes,sprint->practice?2:sprint->category);
        else if(k.confirm) {
            audio.track("forest");
            open(Screen::race);
            sprint->step(true,k.jumpHeld);
            audio.play(Campaign::Cue::flap);
        }
        break;
    case Screen::race:
        if(k.back || k.pause) { open(Screen::rest); break; }
        sprint->step(k.confirm,k.jumpHeld);
        if(sprint->hurt) audio.play(Campaign::Cue::hurt);
        else if(sprint->picked) audio.play(Campaign::Cue::coin);
        else if(sprint->flapped) audio.play(Campaign::Cue::flap);
        if(!sprint->hearts) endSprint();
        break;
    case Screen::rest:
        select(k,3);
        if(k.pause || k.back || (k.confirm && !choice)) open(Screen::race);
        else if(k.confirm && choice==1) endSprint();
        else if(k.confirm) modeMenu();
        break;
    case Screen::report:
        select(k,3);
        if(k.back || (k.confirm && choice==2)) modeMenu();
        else if(k.confirm && choice==1) open(sprint->family?Screen::code:Screen::classes,sprint->practice?2:sprint->category);
        else if(k.confirm) ready(sprint->seed,sprint->category,sprint->practice,sprint->family);
        break;
    default: break;
    }
}
void drawRace() {
    const auto& s=*sprint;
    constexpr int offset=45;
    constexpr SDL_Color rose{255,82,107,255};
    const float shift=-float(Sprint::rounded(s.distance)%64);
    art.tile("forest_fill",shift,offset+236,width+64,38);
    art.tile("forest_top",shift,offset+236,width+64,16);
    for(const auto& g:s.gates) {
        const float x=Sprint::rounded(s.relative(g.spec.x));
        const float top=offset+g.spec.gap_y-g.spec.gap_h/2;
        const float bottom=offset+g.spec.gap_y+g.spec.gap_h/2;
        if(x>=-18 && x<498) {
            for(bool upper:{true,false}) {
                const float y=upper?47:bottom;
                const float h=upper?top-47:offset+236-bottom;
                fill(x-17,y,34,h,{40,36,45,255});
                art.tile("forest_fill",x-15,y,30,h);
                art.draw("plank",x-18,upper?top-9:bottom,36,9);
                fill(x-17,upper?top-2:bottom,34,2,cyan);
            }
        }
        if(g.spec.has_acorns) for(int j=0;j<3;++j) {
            if(!g.taken[j]) art.draw("acorn",x-40-j*22,offset+g.spec.acorn_y[j]-10,20,20,s.tick/6);
        }
        if(s.spikes(g)) {
            const float left=x+80;
            fill(left-2,offset+234,36,4,rose);
            for(int j=0;j<4;++j) for(int row=0;row<5;++row)
                fill(left+j*8+3-row*.75f,offset+216+4*row,2+row*1.5f,4,row<2?cream:rose);
            if(left>138 && left<370) text("!",left+12,offset+199,gold);
        }
    }
    const float y=offset+Sprint::rounded(s.y);
    art.draw("pip",84,y-38,57,45,s.shield?18+(s.tick/8)%2:s.elapsed()-s.last<140?14:8+(s.tick/5)%6);
    panel(5,5,470,40);
    text(s.practice?"PRACTICE":s.family?"FAMILY":s.category?"GALE":"CLASSIC",16,21,gold);
    if(!s.practice) for(int i=0;i<s.hearts;++i) art.draw("ui_heart",92+20*i,17,18,15);
    text("SCORE "+std::to_string(s.score),164,21);
    text("GATES "+std::to_string(s.passes),305,21,cyan);
    art.draw("acorn",394,14,20,20);
    text(std::to_string(s.coins),417,21,gold);
    panel(5,318,470,37);
    const auto hint = s.blocked>0 ? (padLabels() ? "TAP A TO RISE" : "TAP SPACE TO RISE") :
        s.blocked<0 ? (padLabels() ? "RELEASE A TO DROP" : "RELEASE SPACE TO DROP") :
        s.practice ? (padLabels() ? "PRACTICE   /   START TO PAUSE" : "PRACTICE   /   P TO PAUSE") :
        padLabels() ? "A FLAP   /   AVOID RED SPIKES   /   START PAUSE" : "SPACE FLAP   /   AVOID RED SPIKES   /   P PAUSE";
    text(hint,240,333,s.blocked?gold:cream,1,true);
}
void drawSprint() {
    if(screen==Screen::classes) {
        panel(32,29,416,302);
        text("SKY SPRINT",240,56,gold,2,true);
        menu(102,{"CLASSIC","GALE","PRACTICE","MAIN MENU"});
        text(choice==0?"THREE HEARTS   /   GENTLE START":choice==1?"ONE HEART   /   NARROW GAPS":
            choice==2?"SLOW FLIGHT   /   NO SPIKES OR SCORES":"BACK TO BARRELWING",240,249,cyan,1,true);
        if(choice<2) text("BEST "+std::to_string(profile().sprintBest[choice]),240,283,cream,2,true);
        return;
    }
    if(screen==Screen::code) {
        panel(30,43,420,274);
        text("FAMILY CHALLENGE",240,71,gold,2,true);
        text("USE A CODE FROM A SKY SPRINT RUN",240,112,cream,1,true);
        text("BW1-",72,158,cyan,2);
        const auto code=enteredCode();
        for(int i=0;i<6;++i) {
            if(i==cursor) panel(148+i*42,145,36,42);
            text(code.substr(i,1),158+i*42,158,i==cursor?gold:cream,2);
        }
        text(invalidCode?"CHECK THE SIX CHARACTERS":"LEFT / RIGHT MOVE   UP / DOWN CHANGE",240,216,invalidCode?gold:cyan,1,true);
        text(padLabels() ? "A CHECK CODE     B BACK" : "ENTER CHECK CODE     ESC BACK",240,269,cream,1,true);
        return;
    }
    const auto& s=*sprint;
    if(screen==Screen::race || screen==Screen::rest) drawRace();
    if(screen==Screen::race) return;
    if(screen==Screen::rest) {
        panel(47,63,386,232);
        text("PAUSED",240,89,gold,2,true);
        menu(132,{"RESUME","FINISH RUN","QUIT TO TITLE"});
        text("QUIT DISCARDS THIS RUN",240,255,cyan,1,true);
        return;
    }
    panel(32,24,416,312);
    text(s.practice?"PRACTICE":s.category?"GALE":"CLASSIC",240,49,gold,2,true);
    text(s.practice?"UNRANKED":s.code(),240,80,cyan,2,true);
    if(screen==Screen::ready) {
        art.draw("pip",211,104,57,45,SDL_GetTicks()/100%8);
        text("FLY BETWEEN THE POSTS",240,166,cream,1,true);
        text(s.practice?"NO SPIKES   /   NO RECORDS":"RED SPIKES COST A HEART",240,188,cream,1,true);
        if(!s.practice) text(std::string(s.family?"FAMILY BEST ":"CLASS BEST ")+std::to_string(sprintBest()),240,216,cyan,1,true);
        text(padLabels() ? "A TO LAUNCH" : "ENTER TO LAUNCH",240,258,gold,2,true);
        text(padLabels() ? "TAP A TO RISE     B BACK" : "TAP SPACE TO RISE     ESC BACK",240,303,cream,1,true);
    } else {
        text("SCORE "+std::to_string(s.score),240,115,cream,2,true);
        text("GATES "+std::to_string(s.passes)+"    ACORNS "+std::to_string(s.coins),240,148,cream,1,true);
        text(s.practice?"PRACTICE":!s.passes?"PASS A GATE TO RANK":(newBest?"NEW BEST ":"BEST ")+std::to_string(sprintBest()),240,172,gold,1,true);
        if(!resultDelay) menu(208,{"RETRY",s.family?"CHANGE CODE":"CHANGE CLASS","MAIN MENU"});
    }
}
