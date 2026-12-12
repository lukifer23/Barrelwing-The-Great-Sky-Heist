// One- or two-game goodluckOS home. No shell commands or user-supplied paths.
#include <SDL.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "screens.h"
#include "volume.h"

extern int uncompress(unsigned char*, unsigned long*, const unsigned char*, unsigned long);
enum { WIDTH=640, HEIGHT=480 };
enum Page { GAME, SETTINGS, TOOLS, POWER, CONFIRM, SECOND, CAMPAIGN, SPRINT };
enum Action { NONE, UP, DOWN, LEFT, RIGHT, ACCEPT, BACK };
enum Result { STAY=0, PLAY=10, CONFIG, PUPPY, SHUTDOWN, PLAY_SECOND, PLAY_NATIVE };
static bool paired, native;
static enum Page first(void) { return GAME; }
static unsigned char pixels[WIDTH*HEIGHT*3];
#define IMAGE(n) {screen##n, sizeof(screen##n)}
static const struct { const unsigned char *data; unsigned long size; } art[] = {
    IMAGE(0), IMAGE(1), IMAGE(2), IMAGE(3), IMAGE(4),
    IMAGE(5), IMAGE(6), IMAGE(7), IMAGE(8), IMAGE(9), IMAGE(10),
    IMAGE(11), IMAGE(12), IMAGE(13), IMAGE(14), IMAGE(15), IMAGE(16), IMAGE(17), IMAGE(18), IMAGE(19), IMAGE(20), IMAGE(21), IMAGE(22), IMAGE(23), IMAGE(24)
};

static enum Result move(enum Page *page, enum Action action) {
    if (*page == CONFIRM) {
        if (action == BACK) *page = POWER;
        return action == ACCEPT ? SHUTDOWN : STAY;
    }
    if (*page==CAMPAIGN || *page==SPRINT) {
        if (action==ACCEPT) return *page==CAMPAIGN ? PLAY_NATIVE : PLAY;
        if (action==BACK) *page=GAME;
        else if (action==DOWN) *page=SPRINT;
        else if (action==UP) *page=CAMPAIGN;
        return STAY;
    }
    if (action == BACK) *page = first();
    else if (action == UP) *page = paired && *page>=SETTINGS && *page<=POWER ? SECOND : GAME;
    else if (action == DOWN && *page == GAME) *page = paired ? SECOND : SETTINGS;
    else if (action == DOWN && *page == SECOND) *page = SETTINGS;
    else if (action == LEFT && *page > SETTINGS && *page <= POWER) --*page;
    else if (action == RIGHT && *page >= SETTINGS && *page < POWER) ++*page;
    else if (action == ACCEPT) {
        if (*page==GAME && native) { *page=CAMPAIGN; return STAY; }
        if (*page == SECOND) return PLAY_SECOND;
        if (*page == POWER) *page = CONFIRM;
        else return *page == GAME ? PLAY : *page == SETTINGS ? CONFIG : PUPPY;
    }
    return STAY;
}

static bool draw(SDL_Renderer *renderer, SDL_Texture *texture, enum Page page, int level) {
    const int index = page>=CAMPAIGN ? 23+(page-CAMPAIGN) : page + (native ? (paired ? 17 : 11) : (paired ? 5 : 0));
    unsigned long bytes = sizeof pixels;
    if (uncompress(pixels, &bytes, art[index].data, art[index].size) || bytes != sizeof pixels)
        return false;
    if (SDL_UpdateTexture(texture, NULL, pixels, WIDTH*3) ||
        SDL_RenderClear(renderer) || SDL_RenderCopy(renderer,texture,NULL,NULL)) return false;
    if (level>=0) {
        // Speaker and a high-contrast meter above the game card.
        SDL_SetRenderDrawColor(renderer,7,17,37,255);
        SDL_RenderFillRect(renderer,&(SDL_Rect){156,5,328,48});
        SDL_SetRenderDrawColor(renderer,255,202,80,255);
        SDL_RenderFillRect(renderer,&(SDL_Rect){171,23,10,13});
        for (int i=0;i<12;++i) SDL_RenderDrawLine(renderer,181+i,23-i,181+i,35+i);
        SDL_SetRenderDrawColor(renderer,49,73,103,255);
        SDL_RenderFillRect(renderer,&(SDL_Rect){210,20,258,18});
        if (level) {
            SDL_SetRenderDrawColor(renderer,101,231,202,255);
            SDL_RenderFillRect(renderer,&(SDL_Rect){210,20,(258*level+99)/100,18});
        } else {
            SDL_SetRenderDrawColor(renderer,255,80,90,255);
            for (int i=0;i<4;++i) SDL_RenderDrawLine(renderer,167+i,45,195+i,12);
        }
    }
    SDL_RenderPresent(renderer);
    return true;
}

static enum Action decode(int button) {
    switch (button) {
        case SDL_CONTROLLER_BUTTON_DPAD_UP: return UP;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return DOWN;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return LEFT;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return RIGHT;
        case SDL_CONTROLLER_BUTTON_A: return ACCEPT;
        case SDL_CONTROLLER_BUTTON_B: return BACK;
        default: return NONE;
    }
}

static enum Action key(SDL_Keycode code) {
    switch(code) {
        case SDLK_UP: return UP;
        case SDLK_DOWN: return DOWN;
        case SDLK_LEFT: return LEFT;
        case SDLK_RIGHT: return RIGHT;
        case SDLK_RETURN: return ACCEPT;
        case SDLK_ESCAPE: return BACK;
        default: return NONE;
    }
}

static SDL_GameController *controller(void) {
    for (int i=0; i<SDL_NumJoysticks(); ++i) {
        if (!SDL_IsGameController(i)) continue;
        SDL_GameController *pad = SDL_GameControllerOpen(i);
        if (pad) return pad;
    }
    return NULL;
}

static bool neutral(SDL_GameController *pad) {
    if (pad) for (int i=0; i<SDL_CONTROLLER_BUTTON_MAX; ++i)
        if (SDL_GameControllerGetButton(pad,(SDL_GameControllerButton)i)) return false;
    return true;
}

static int home(SDL_Renderer *r, SDL_Texture *t) {
    enum Page page=first();
    SDL_GameController *pad=controller();
#ifdef __arm__
    if (!pad) return PUPPY;
#endif
    struct Volume volume=mixer();
    int meter=-1;
    Uint32 expiry=0;
    enum Result result=STAY;
    bool dirty=true, armed=false, focus=true;
    Uint32 last=SDL_GetTicks();
    while (result==STAY) {
        if (changed(&volume)) {
            meter=volume.level; expiry=SDL_GetTicks()+1500; dirty=true;
        } else if (meter>=0 && SDL_TICKS_PASSED(SDL_GetTicks(),expiry)) {
            meter=-1; dirty=true;
        }
        if (dirty && !draw(r,t,page,meter)) { result=PUPPY; break; }
        dirty=false;
        SDL_Event e;
        if (!armed && focus && SDL_GetTicks()-last>=180 && neutral(pad)) armed=true;
        if (!SDL_WaitEventTimeout(&e,armed ? 65 : 20)) continue;
        enum Action action=NONE;
        if (e.type==SDL_QUIT) result=PUPPY;
        if (e.type==SDL_CONTROLLERDEVICEADDED && !pad) {
            pad=controller(); armed=false; last=SDL_GetTicks();
        }
        if (e.type==SDL_CONTROLLERDEVICEREMOVED && pad && !SDL_GameControllerGetAttached(pad)) {
            SDL_GameControllerClose(pad); pad=controller();
            page=first(); dirty=true; armed=false; last=SDL_GetTicks();
        }
        if (e.type==SDL_WINDOWEVENT) {
            dirty=true;
            if (e.window.event==SDL_WINDOWEVENT_FOCUS_LOST || e.window.event==SDL_WINDOWEVENT_FOCUS_GAINED) {
                focus=e.window.event==SDL_WINDOWEVENT_FOCUS_GAINED;
                page=first(); armed=false; last=SDL_GetTicks();
            }
        }
        if (e.type==SDL_RENDER_DEVICE_RESET || e.type==SDL_RENDER_TARGETS_RESET) dirty=true;
        if (!focus || !armed) continue;
        if (e.type==SDL_KEYDOWN && !e.key.repeat) action=key(e.key.keysym.sym);
        if (e.type==SDL_CONTROLLERBUTTONDOWN && pad &&
            e.cbutton.which==SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad)))
            action=decode(e.cbutton.button);
        if (action!=NONE) {
            enum Page old=page;
            result=move(&page,action);
            dirty=page!=old;
            if (page==CONFIRM || (old==GAME && page==CAMPAIGN)) { armed=false; last=SDL_GetTicks(); }
        }
    }
    if (volume.fd>=0) close(volume.fd);
    if (pad) SDL_GameControllerClose(pad);
    return result;
}

static int check(SDL_Renderer *r, SDL_Texture *t) {
    native=true;
    for(int has=0;has<2;++has) {
        paired=has;
        enum Page test=first();
        for(int i=0;i<=SPRINT;++i) if(!draw(r,t,(enum Page)i,-1)) return 1;
        if(test!=GAME || move(&test,ACCEPT)!=STAY || test!=CAMPAIGN) return 1;
        if(move(&test,ACCEPT)!=PLAY_NATIVE) return 1;
        move(&test,DOWN);
        if(test!=SPRINT || move(&test,ACCEPT)!=PLAY) return 1;
        move(&test,UP);
        if(test!=CAMPAIGN || move(&test,BACK)!=STAY || test!=GAME) return 1;
        move(&test,DOWN);
        if(move(&test,ACCEPT)!=(paired ? PLAY_SECOND : CONFIG)) return 1;
        move(&test,BACK);
        if(test!=GAME || move(&test,ACCEPT)!=STAY || test!=CAMPAIGN) return 1;
        move(&test,DOWN);
        if(move(&test,BACK)!=STAY || test!=GAME) return 1;
    }
    native=false;
    enum Page p=GAME;
    paired=true;
    for(int i=0;i<=SECOND;i++) if(!draw(r,t,(enum Page)i,-1)) return 1;
    move(&p,DOWN);
    if(move(&p,ACCEPT)!=PLAY_SECOND) return 1;
    move(&p,LEFT);
    if(p!=SECOND) return 1;
    move(&p,DOWN);
    if(move(&p,ACCEPT)!=CONFIG) return 1;
    move(&p,UP);
    if(p!=SECOND) return 1;
    move(&p,UP);
    if(move(&p,ACCEPT)!=PLAY) return 1;
    paired=false;
    for(int i=0;i<=CONFIRM;i++) if(!draw(r,t,(enum Page)i,-1)) return 1;
    if(percentage(46,0,63,true)!=73 || percentage(63,0,63,true)!=100 ||
       percentage(46,0,63,false)!=0 || percentage(0,0,0,true)!=-1) return 1;
    for(int i=0;i<=100;i+=50) if(!draw(r,t,GAME,i)) return 1;
    if(move(&p,decode(SDL_CONTROLLER_BUTTON_A))!=PLAY) return 1;
    move(&p,decode(SDL_CONTROLLER_BUTTON_DPAD_DOWN));
    if(move(&p,ACCEPT)!=CONFIG) return 1;
    move(&p,RIGHT);
    if(move(&p,ACCEPT)!=PUPPY) return 1;
    move(&p,RIGHT);
    if(move(&p,ACCEPT)!=STAY || p!=CONFIRM) return 1;
    if(move(&p,BACK)!=STAY || p!=POWER) return 1;
    move(&p,ACCEPT);
    if(move(&p,ACCEPT)!=SHUTDOWN) return 1;
    puts("25 640x480 screens, selection, tools and power confirmation passed");
    return 0;
}

int main(int argc,char **argv) {
    if (argc==2 && !strcmp(argv[1],"--volume")) return messages(false);
    if (argc==2 && !strcmp(argv[1],"--level")) return messages(true);
    paired=argc>=2 && !strcmp(argv[1],"--pair");
    native=argc>=2 && !strcmp(argv[argc-1],"--native");
    bool verify=argc==2 && !strcmp(argv[1],"--verify");
    if (SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMECONTROLLER)) return 1;
    SDL_ShowCursor(SDL_DISABLE);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"nearest");
    SDL_Window *w=SDL_CreateWindow("Barrelwing", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        WIDTH,HEIGHT,verify ? SDL_WINDOW_HIDDEN : SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_Renderer *r=w ? SDL_CreateRenderer(w,-1,0) : NULL;
    SDL_Texture *t=r ? SDL_CreateTexture(r,SDL_PIXELFORMAT_RGB24,SDL_TEXTUREACCESS_STREAMING,WIDTH,HEIGHT) : NULL;
    int result=1;
    if(t && SDL_RenderSetLogicalSize(r,WIDTH,HEIGHT)==0) result=verify ? check(r,t) : home(r,t);
    else fprintf(stderr,"Home display: %s\n",SDL_GetError());
    if(t) SDL_DestroyTexture(t);
    if(r) SDL_DestroyRenderer(r);
    if(w) SDL_DestroyWindow(w);
    SDL_Quit();
    return result;
}
