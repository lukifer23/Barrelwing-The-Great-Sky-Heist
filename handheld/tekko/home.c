// Single-game goodluckOS home. No shell commands or user-supplied paths.
#include <SDL.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "screens.h"

extern int uncompress(unsigned char*, unsigned long*, const unsigned char*, unsigned long);
enum { WIDTH=640, HEIGHT=480 };
enum Page { GAME, SETTINGS, TOOLS, POWER, CONFIRM };
enum Action { NONE, UP, DOWN, LEFT, RIGHT, ACCEPT, BACK };
enum Result { STAY=0, PLAY=10, CONFIG, PUPPY, SHUTDOWN };
static unsigned char pixels[WIDTH*HEIGHT*3];
#define IMAGE(n) {screen##n, sizeof(screen##n)}
static const struct { const unsigned char *data; unsigned long size; } art[] = {
    IMAGE(0), IMAGE(1), IMAGE(2), IMAGE(3), IMAGE(4)
};

static enum Result move(enum Page *page, enum Action action) {
    if (*page == CONFIRM) {
        if (action == BACK) *page = POWER;
        return action == ACCEPT ? SHUTDOWN : STAY;
    }
    if (action == BACK || action == UP) *page = GAME;
    else if (action == DOWN && *page == GAME) *page = SETTINGS;
    else if (action == LEFT && *page > SETTINGS) --*page;
    else if (action == RIGHT && *page >= SETTINGS && *page < POWER) ++*page;
    else if (action == ACCEPT) {
        if (*page == POWER) *page = CONFIRM;
        else return *page == GAME ? PLAY : *page == SETTINGS ? CONFIG : PUPPY;
    }
    return STAY;
}

static bool draw(SDL_Renderer *renderer, SDL_Texture *texture, enum Page page) {
    unsigned long bytes = sizeof pixels;
    if (uncompress(pixels, &bytes, art[page].data, art[page].size) || bytes != sizeof pixels)
        return false;
    if (SDL_UpdateTexture(texture, NULL, pixels, WIDTH*3) ||
        SDL_RenderClear(renderer) || SDL_RenderCopy(renderer,texture,NULL,NULL)) return false;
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
    enum Page page=GAME;
    SDL_GameController *pad=controller();
#ifdef __arm__
    if (!pad) return PUPPY;
#endif
    enum Result result=STAY;
    bool dirty=true, armed=false, focus=true;
    Uint32 last=SDL_GetTicks();
    while (result==STAY) {
        if (dirty && !draw(r,t,page)) { result=PUPPY; break; }
        dirty=false;
        SDL_Event e;
        if (!armed && focus && SDL_GetTicks()-last>=180 && neutral(pad)) armed=true;
        if (!SDL_WaitEventTimeout(&e,armed ? 250 : 20)) continue;
        enum Action action=NONE;
        if (e.type==SDL_QUIT) result=PUPPY;
        if (e.type==SDL_CONTROLLERDEVICEADDED && !pad) {
            pad=controller(); armed=false; last=SDL_GetTicks();
        }
        if (e.type==SDL_CONTROLLERDEVICEREMOVED && pad && !SDL_GameControllerGetAttached(pad)) {
            SDL_GameControllerClose(pad); pad=controller();
            page=GAME; dirty=true; armed=false; last=SDL_GetTicks();
        }
        if (e.type==SDL_WINDOWEVENT) {
            dirty=true;
            if (e.window.event==SDL_WINDOWEVENT_FOCUS_LOST || e.window.event==SDL_WINDOWEVENT_FOCUS_GAINED) {
                focus=e.window.event==SDL_WINDOWEVENT_FOCUS_GAINED;
                page=GAME; armed=false; last=SDL_GetTicks();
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
            if (page==CONFIRM) { armed=false; last=SDL_GetTicks(); }
        }
    }
    if (pad) SDL_GameControllerClose(pad);
    return result;
}

static int check(SDL_Renderer *r, SDL_Texture *t) {
    enum Page p=GAME;
    for(int i=0;i<=CONFIRM;i++) if(!draw(r,t,(enum Page)i)) return 1;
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
    puts("Five 640x480 screens, selection, tools and power confirmation passed");
    return 0;
}

int main(int argc,char **argv) {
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
