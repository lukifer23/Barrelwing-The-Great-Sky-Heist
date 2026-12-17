int horizontalStep(const Buttons& k) {
    const int axis=(k.move>.5f)-(k.move<-.5f);
    int step=k.cursorStep ? k.cursorStep : axis!=previousAxis ? axis : 0;
    previousAxis=axis;
    return step;
}
static constexpr const char* modes[]={"CAMPAIGN","SKY SPRINT","FAMILY CHALLENGE","BARREL BRAWL","SCOREBOARD","CONTROLS","EXIT GAME"};
void drawTitle() {
    static constexpr const char* hints[]={
        "3 DELIVERIES    /    SAVE AT FLAGS",
        "FLY THROUGH GATES    /    BEAT YOUR BEST",
        "ENTER A BW1 CODE FROM SKY SPRINT",
        "KNOCK THE CPU OFF THE STAGE",
        "COMPARE SCORES AND CHECK SAVES",
        "BUTTONS AND FRAME RATE",
        "RETURN TO DEVICE HOME"};
    panel(32,10,416,340);
    text("BARRELWING",217,30,cream,3,true);
    art.draw("pip",355,17,57,45,SDL_GetTicks()/100%8);
    for(int i=0;i<7;++i) {
        int y=76+i*29+(i>=4?11:0);
        if(i==choice) {
            fill(53,y-5,374,26,{50,70,94,255});
            fill(53,y-5,4,26,gold);
            text(">",71,y,gold,2);
        }
        text(modes[i],103,y,choice==i?gold:i<4?cream:cyan,2);
    }
    text(hints[choice],240,297,cyan,1,true);
    text(padLabels()?"UP / DOWN    A SELECT    B EXIT":"ARROWS    ENTER SELECT    ESC EXIT",240,324,gold,1,true);
}
bool padLabels() const {
#ifdef BARRELWING_SDL2
    return true;
#else
    return controls.connected();
#endif
}
int recordPage=0, fps=0, refresh=0;
void drawRecords() {
    panel(19,11,442,338);
    text("SCOREBOARD",240,29,gold,2,true);
    text(recordPage?"<   FAMILY CHALLENGE   >":"<   PERSONAL BESTS   >",240,64,cyan,1,true);
    if(recordPage) {
        const auto& runs=journal.save.profiles[choice].family;
        text("PROFILE "+std::to_string(choice+1),240,90,cream,1.5f,true);
        if(runs.empty()) text("NO RANKED COURSES YET",240,172,cream,1,true);
        int row=0;
        for(auto [key,score]:runs) {
            std::string code="BW1-000000";
            barrelwing::encode_challenge(key/2,key%2,code.data()+4);
            text(code,116,117+row*15,cyan);
            text(std::to_string(score),282,117+row++*15,gold);
        }
        text("UP / DOWN PROFILE",240,305,cream,1,true);
    } else {
        const char* labels[]={"ACORN TRAIL","BARREL BRIDGE","CLOUDVINE","CLASSIC","GALE","BRAWL W / L","KNOCKOUTS","BEST STREAK"};
        for(int i=0;i<8;++i) text(labels[i],35,117+i*21,cream);
        for(int i=0;i<3;++i) {
            const auto& p=journal.save.profiles[i];
            int x=195+100*i;
            if(i==choice) fill(x-47,84,94,201,{44,61,85,255});
            text("PLAYER "+std::to_string(i+1),x,94,i==choice?gold:cyan,1,true);
            int scores[]={p.best(1),p.best(2),p.best(3),p.sprintBest[0],p.sprintBest[1],p.wins,p.kos,p.bestStreak};
            for(int j=0;j<8;++j) text(j==5?std::to_string(p.wins)+" / "+std::to_string(p.losses):
                scores[j]?std::to_string(scores[j]):"-",x,117+j*21,i==choice?gold:cream,1,true);
        }
        text(saveSummary(choice),240,298,cyan,1,true);
    }
    text("LEFT / RIGHT PAGE    UP / DOWN PLAYER    B BACK",240,326,gold,1,true);
}
std::string saveSummary(int i) const {
    const auto& run=journal.save.profiles[i].run;
    std::string prefix="PLAYER "+std::to_string(i+1)+"   ";
    if(!run) return prefix+"NO ACTIVE DELIVERY";
    return prefix+std::string(content::stages[stageIndex(run->stageId)].title)+(run->checkpoint?"  /  FLAG":"  /  START");
}
void drawControls() {
    panel(23,12,434,336);
    text("CONTROLS",240,31,gold,2,true);
    text("D-PAD / STICK   MOVE AND CLIMB",240,71,cream,1,true);
    text(padLabels()?"A   JUMP / FLAP        START   PAUSE":"SPACE JUMP    J DASH    K HIT    P PAUSE",240,93,cream,1,true);
    text("B   DASH IN CAMPAIGN AND BRAWL",240,115,cream,1,true);
    text("BRAWL   UP + B LIFT   DOWN + B PARRY",240,137,cyan,1,true);
    text("HOLD HIT TO ATTACK   UP / DOWN TO AIM",240,159,cyan,1,true);
    menu(192,{journal.save.swapAttack?"BRAWL HIT    Y":"BRAWL HIT    X",journal.save.showFps?"SHOW FPS    ON":"SHOW FPS   OFF","BACK"});
    text("SIM 60 HZ   SDL MODE "+(refresh?std::to_string(refresh)+" HZ":std::string("UNKNOWN")),240,294,cyan,1,true);
    text("A CHANGE    B BACK    AUTO SAVE",240,321,gold,1,true);
}
