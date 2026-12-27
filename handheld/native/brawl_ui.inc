// Part of Game. Setup changes are committed when a match starts.
BrawlSetup exhibition;
std::optional<Brawl> bout;
static constexpr const char* arenas[]={"CANOPY COURT","UNSAFE WORKPLACE","RETURN TO THUNDER"};
static constexpr const char* levels[]={"EASY","NORMAL","HARD"};
static constexpr SDL_Color coral{255,148,131,255};

void startBout() {
    profile().setup=exhibition;
    journal.enqueue();
    bout.emplace(exhibition);
    audio.track("forest");
    open(Screen::fight);
}
void brawlStep(const Buttons& k) {
    if(screen==Screen::setup) {
        select(k,6);
        if(k.back) { open(Screen::profiles,journal.save.selected); return; }
        if(k.pause || (!choice && k.confirm)) { startBout(); return; }
        int* values[]={nullptr,&exhibition.player,&exhibition.cpu,&exhibition.race,&exhibition.arena,&exhibition.difficulty};
        constexpr int counts[]={0,5,5,2,3,3};
        int direction=horizontalStep(k);
        if(choice && (direction || k.confirm)) {
            auto& v=*values[choice];
            v=(v+counts[choice]+(direction?direction:1))%counts[choice];
        }
    } else if(screen==Screen::fight) {
        if(k.pause || k.back) { open(Screen::breakTime); return; }
        bout->step({k.move,(k.vertical>.4f)-(k.vertical<-.4f),k.confirm,k.dash,
            journal.save.swapAttack?k.altHit:k.hit});
        if(bout->parried) audio.play(Campaign::Cue::magic);
        else if(bout->struck) audio.play(Campaign::Cue::stomp);
        if(bout->winner>=0) {
            auto& p=profile();
            if(!bout->winner) { ++p.wins; p.bestStreak=std::max(p.bestStreak,++p.streak); }
            else { ++p.losses; p.streak=0; }
            p.kos+=bout->fighters[0].kos;
            journal.enqueue();
            audio.track("title");
            open(Screen::verdict);
        }
    } else {
        bool paused=screen==Screen::breakTime;
        select(k,3);
        if(paused && (k.pause || k.back || (k.confirm && !choice))) open(Screen::fight);
        else if(!paused && k.back) modeMenu();
        else if(k.confirm) {
            if(!choice) startBout();
            else if(choice==1) { audio.track("title"); open(Screen::setup); }
            else modeMenu();
        }
    }
}
void drawBrawl() {
    auto& s=exhibition;
    if(screen==Screen::setup) {
        panel(24,10,432,340);
        text("BARREL BRAWL",240,25,gold,2,true);
        for(int i:{0,1}) {
            const auto& c=Brawl::roster[i?s.cpu:s.player];
            float x=i?342:138;
            art.draw(c.sprite,x-28,46,57,45,SDL_GetTicks()/100%8,i);
            text(c.move,x,93,i?coral:cyan,1,true);
        }
        text("VS",240,65,cream,2,true);
        const char* labels[]={"START MATCH","YOU","CPU","RULE","ARENA","CPU LEVEL"};
        const char* options[]={"",Brawl::roster[s.player].name,Brawl::roster[s.cpu].name,
            s.race?"KO RACE   90 SEC":"3 STOCK   3 MIN",arenas[s.arena],levels[s.difficulty]};
        for(int i=0;i<6;++i) {
            int y=117+26*i;
            if(i==choice) fill(43,y-6,394,23,{52,68,92,255});
            text(labels[i],59,y,i==choice?gold:cream,1.5f);
            if(i) text(i==choice?"< "+std::string(options[i])+" >":options[i],310,y,i==choice?gold:cyan,1.5f,true);
        }
        text(padLabels() ? "LEFT / RIGHT CHANGE    START PLAY    B BACK" : "LEFT / RIGHT CHANGE    P PLAY    ESC BACK",240,278,gold,1,true);
        text(!padLabels() ? "SPACE JUMP   J DASH   HOLD K TO HIT" : journal.save.swapAttack?"A JUMP   B DASH   HOLD Y TO HIT":"A JUMP   B DASH   HOLD X TO HIT",240,303,cream,1,true);
        text(padLabels() ? "UP + B RECOVER    DOWN + B PARRY" : "UP + J RECOVER    DOWN + J PARRY",240,322,cyan,1,true);
        return;
    }
    auto& m=*bout;
    if(screen==Screen::verdict || screen==Screen::breakTime) {
        bool paused=screen==Screen::breakTime;
        panel(43,50,394,260);
        text(paused?"PAUSED":m.winner?"CPU WINS":"YOU WIN",240,78,gold,2,true);
        text("KOS   YOU "+std::to_string(m.fighters[0].kos)+"   CPU "+std::to_string(m.fighters[1].kos),240,119,cyan,1.5f,true);
        if(!resultDelay) menu(157,{paused?"RESUME":"REMATCH","MATCH SETUP","MAIN MENU"});
        text(paused?"LEAVING ENDS THIS MATCH WITHOUT A RECORD":
            "PROFILE "+std::to_string(journal.save.selected+1)+"   WINS "+std::to_string(profile().wins)+"   LOSSES "+std::to_string(profile().losses),240,275,cream,1,true);
        return;
    }
    for(auto p:Brawl::stages[s.arena]) {
        fill(p.left,p.y+5,p.right-p.left,10,{44,33,46,255});
        art.tile(s.arena==0?"forest_top":s.arena==1?"factory_top":"storm_top",p.left,p.y,p.right-p.left,12);
        if(s.arena==1 && p.y==174) text(m.ticks/180%2?"> > >":"< < <",240,176,gold,1,true);
    }
    panel(6,301,468,54);
    for(int i:{0,1}) {
        auto& f=m.fighters[i];
        const auto& c=Brawl::roster[m.pick(i)];
        auto color=i?coral:cyan;
        float x=f.x,y=f.y;
        if(f.guard || f.shield) fill(x-17,y-34,34,35,{122,241,255,128});
        int frame=f.stun?18:!f.grounded?14:std::abs(f.vx)>.5f?8+m.ticks/5%6:m.ticks/7%8;
        art.draw(c.sprite,x-28,y-35,57,45,frame,f.face<0);
        float label=std::clamp(x,25.f,455.f);
        fill(label-19,y-49,38,13,{14,22,42,228});
        text(f.windup?"HIT!":i?"CPU":"YOU",label,y-46,f.windup?gold:color,1,true);
        if(f.swing || f.windup) {
            float reach=f.aim?40:m.pick(i)==0?48:38;
            for(int j=-3;j<=3;++j) {
                float r=reach-j*j;
                fill(x+(f.aim?j*5:f.face*r)-3,y-19+(f.aim?f.aim*r:j*5),6,f.swing?6:2,f.swing?gold:color);
            }
        }
        float left=18+i*262;
        text(std::string(i?"CPU ":"YOU ")+c.name,left,311,color);
        text(std::to_string(f.damage)+"%",left,328,cream,2);
        text(s.race?"KO "+std::to_string(f.kos):"LIVES "+std::to_string(f.stocks),left+103,311,gold);
        text(f.dash?"CHARGING":"DASH OK",left+103,332,f.dash?cream:color);
    }
    text(m.sudden?"SD":std::to_string((m.remaining()+59)/60),240,321,gold,1.5f,true);
    if(m.countdown) {
        panel(96,77,288,42);
        text(m.sudden?"SUDDEN DELIVERY":std::to_string((m.countdown+29)/30),240,90,gold,2,true);
    }
}
