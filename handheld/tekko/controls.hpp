class Controls {
    bw::StickVertical stick;
    SDL_GameController* pad = nullptr;
    bool ready = false, analog = false;
    Buttons edges;
    bool east=false;
    bool pressed(SDL_GameControllerButton b) const { return pad && SDL_GameControllerGetButton(pad,b); }
    void connect() {
        for (int i=0; !pad && i<SDL_NumJoysticks(); ++i)
            if (SDL_IsGameController(i)) pad=SDL_GameControllerOpen(i);
        ready=false;
        analog=false; stick={};
        edges={}; east=false;
        if (pad) SDL_Log("Gamepad connected");
    }
    SDL_JoystickID id() const { return SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad)); }
public:
    Controls() { connect(); }
    ~Controls() { if (pad) SDL_GameControllerClose(pad); }
    bool connected() const { return pad!=nullptr; }
    bool removed(const SDL_Event& e) const {
        return pad && e.type==SDL_CONTROLLERDEVICEREMOVED && e.cdevice.which==id();
    }
    void handle(const SDL_Event& e) {
        if (removed(e)) { SDL_GameControllerClose(pad); pad=nullptr; connect(); }
        if (!pad && e.type==SDL_CONTROLLERDEVICEADDED) connect();
        if (e.type==SDL_APP_WILLENTERBACKGROUND || e.type==SDL_APP_DIDENTERFOREGROUND ||
            (e.type==SDL_WINDOWEVENT && (e.window.event==SDL_WINDOWEVENT_FOCUS_LOST ||
                                        e.window.event==SDL_WINDOWEVENT_FOCUS_GAINED))) {
            ready=false; analog=false; stick={}; edges={}; east=false;
        }
        if (ready && pad && e.type==SDL_CONTROLLERBUTTONDOWN && e.cbutton.which==id()) {
            switch(e.cbutton.button) {
                case SDL_CONTROLLER_BUTTON_A: edges.confirm=true; break;
                case SDL_CONTROLLER_BUTTON_B: east=true; break;
                case SDL_CONTROLLER_BUTTON_X: edges.hit=true; break;
                case SDL_CONTROLLER_BUTTON_Y: edges.altHit=true; break;
                case SDL_CONTROLLER_BUTTON_START: edges.pause=true; break;
                case SDL_CONTROLLER_BUTTON_DPAD_LEFT: edges.cursorStep=-1; break;
                case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: edges.cursorStep=1; break;
                case SDL_CONTROLLER_BUTTON_DPAD_UP: edges.up=true; break;
                case SDL_CONTROLLER_BUTTON_DPAD_DOWN: edges.down=true; break;
            }
        }
        if (e.type==SDL_KEYDOWN && !e.key.repeat) {
            switch(e.key.keysym.scancode) {
                case SDL_SCANCODE_SPACE: case SDL_SCANCODE_RETURN: edges.confirm=true; break;
                case SDL_SCANCODE_ESCAPE: edges.back=true; break;
                case SDL_SCANCODE_P: edges.pause=true; break;
                case SDL_SCANCODE_K: edges.hit=edges.altHit=true; break;
                case SDL_SCANCODE_J: edges.dash=true; break;
                case SDL_SCANCODE_LEFT: case SDL_SCANCODE_A: edges.cursorStep=-1; break;
                case SDL_SCANCODE_RIGHT: case SDL_SCANCODE_D: edges.cursorStep=1; break;
                case SDL_SCANCODE_UP: case SDL_SCANCODE_W: edges.up=true; break;
                case SDL_SCANCODE_DOWN: case SDL_SCANCODE_S: edges.down=true; break;
                default: break;
            }
        }
    }
    Buttons take(bool playing) {
        Buttons k=edges; edges={};
        const auto* keys=SDL_GetKeyboardState(nullptr);
        k.hit |= keys[SDL_SCANCODE_K]; k.altHit |= keys[SDL_SCANCODE_K];
        k.jumpHeld=keys[SDL_SCANCODE_SPACE];
        k.move=int(keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_D])-int(keys[SDL_SCANCODE_LEFT] || keys[SDL_SCANCODE_A]);
        k.vertical=int(keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_S])-int(keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W]);
        const auto movement = [&] {
            // Preserve taps which began and ended between two simulation ticks.
            if (playing && !k.vertical) k.vertical=int(k.down)-int(k.up);
            if (playing && !k.move) k.move=k.cursorStep;
            return k;
        };
        if (!pad) return movement();
        float x=SDL_GameControllerGetAxis(pad,SDL_CONTROLLER_AXIS_LEFTX)/32768.f;
        float y=SDL_GameControllerGetAxis(pad,SDL_CONTROLLER_AXIS_LEFTY)/32768.f;
        if (!ready) {
            ready=std::abs(x)<.18f && std::abs(y)<.18f;
            for (int i=0;i<SDL_CONTROLLER_BUTTON_MAX;++i)
                if (pressed(SDL_GameControllerButton(i))) ready=false;
            // A drifting pad awaiting neutral must not swallow keyboard input.
            return movement();
        }
        if (east) {
            if(playing) k.dash=true;
            else k.back=true;
            east=false;
        }
        k.hit |= pressed(SDL_CONTROLLER_BUTTON_X);
        k.altHit |= pressed(SDL_CONTROLLER_BUTTON_Y);
        k.jumpHeld |= pressed(SDL_CONTROLLER_BUTTON_A);
        const int dx=pressed(SDL_CONTROLLER_BUTTON_DPAD_RIGHT)-pressed(SDL_CONTROLLER_BUTTON_DPAD_LEFT);
        const int dy=pressed(SDL_CONTROLLER_BUTTON_DPAD_DOWN)-pressed(SDL_CONTROLLER_BUTTON_DPAD_UP);
        analog=std::abs(x)>(analog?.18f:.25f);
        if (!k.move) k.move=dx ? dx : analog ? std::copysign((std::abs(x)-.18f)/.82f,x) : 0;
        const int prior=stick.direction;
        const int vertical=stick.sample(y);
        if (!playing && !dy && vertical!=prior) {
            k.up |= vertical<0;
            k.down |= vertical>0;
        }
        if (!k.vertical) k.vertical=dy ? dy : vertical;
        return movement();
    }
};
