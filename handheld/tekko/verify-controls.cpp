// Exercise the SDL event queue and polled state together on Linux. This
// is a virtual gamepad and never needs a physical pad or a player save.
#define BARRELWING_SDL2
#define BARRELWING_FRONTEND_TEST
#include "../native/desktop.cpp"
#include "../native/isolated.hpp"

namespace {
void verifyPad(SDL_Renderer* renderer, const Path& work) {
    using Button=SDL_GameControllerButton;
    const auto attach=[] {
        const int id=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,SDL_CONTROLLER_AXIS_MAX,SDL_CONTROLLER_BUTTON_MAX,0);
        check(id>=0 && SDL_IsGameController(id),"Virtual gamepad");
        return id;
    };
    int pad=attach();
    auto* joystick=SDL_JoystickOpen(pad);
    check(joystick,"Open test pad");
    Game game(renderer,Path{},work/"saves");
    const auto events=[&] {
        SDL_JoystickUpdate();
        SDL_Event event;
        while (SDL_PollEvent(&event)) game.handle(event);
    };
    const auto step=[&] {
        events();
        check(game.step(),"Unexpected exit");
    };
    const auto set=[&](Button button, bool held) {
        check(SDL_JoystickSetVirtualButton(joystick,button,held)==0,"Set button");
        events();
    };
    const auto tap=[&](Button button) {
        set(button,true);
        set(button,false); // Both events arrive between two simulation steps.
        step();
    };
    const auto axis=[&](int value) {
        check(SDL_JoystickSetVirtualAxis(joystick,SDL_CONTROLLER_AXIS_LEFTX,Sint16(value))==0,"Set axis");
        step();
    };
    constexpr Button A=SDL_CONTROLLER_BUTTON_A, B=SDL_CONTROLLER_BUTTON_B, start=SDL_CONTROLLER_BUTTON_START;
    set(A,true);
    for (int i=0;i<12;++i) step();
    check(game.atTitle(),"Launch button leaked through the neutral check");
    set(A,false); step();
    tap(A); tap(A);
    check(game.routeSelection()==0,"Quick taps failed to open the book");
    set(SDL_CONTROLLER_BUTTON_Y,true);
    for (int i=0;i<40;++i) step();
    check(game.routeSelection()==12,"Held Y skipped chapters");
    set(SDL_CONTROLLER_BUTTON_Y,false); step();
    tap(SDL_CONTROLLER_BUTTON_X);
    check(game.routeSelection()==0,"X did not turn the page");
    tap(SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
    tap(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
    check(game.routeSelection()==5,"D-pad navigation lost a tap");
    tap(start);
    check(game.routeSelection()==0,"Start did not find the next delivery");
    tap(A);
    check(game.atControls(),"Failed to launch");
    const auto x=game.active().courier.x;
    axis(5400);
    check(game.active().courier.x==x,"Stick drift");
    axis(29000);
    check(game.active().courier.x>x,"Analog movement");
    axis(0);
    for (int i=0; i<15; ++i) step();
    check(game.active().courier.vx==0,"Stick did not return to neutral");
    tap(SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
    check(game.active().courier.vx>0,"A quick step was lost");
    tap(A);
    check(game.active().courier.vy<0,"A did not jump");
    tap(B);
    check(game.atControls() && game.active().dashing(),"B did not dash");
    tap(start);
    const auto paused=game.active().progress.ticks;
    for (int i=0;i<4;++i) step();
    check(!game.atControls() && game.active().progress.ticks==paused,"Start failed to pause");
    tap(B);
    check(game.atControls() && game.active().progress.ticks==paused,"B did not resume");
    SDL_JoystickClose(joystick);
    check(SDL_JoystickDetachVirtual(pad)==0,"Detach gamepad");
    step();
    check(!game.atControls(),"Disconnect failed to pause");
    pad=attach();
    joystick=SDL_JoystickOpen(pad);
    check(joystick,"Reconnect gamepad");
    set(A,true); step();
    check(!game.atControls(),"A held on reconnect resumed play");
    set(A,false); step();
    tap(A);
    check(game.atControls(),"Resume after reconnect failed");
    SDL_Event focus{};
    focus.type=SDL_WINDOWEVENT;
    focus.window.event=SDL_WINDOWEVENT_FOCUS_LOST;
    game.handle(focus);
    check(!game.atControls(),"Lost focus failed to pause");
    const auto before = game.active().progress.ticks;
    step(); tap(A); tap(start);
    check(!game.atControls() && game.active().progress.ticks==before, "Background pad resumed play");
    set(A,true);
    focus.window.event=SDL_WINDOWEVENT_FOCUS_GAINED;
    game.handle(focus);
    step();
    check(!game.atControls(),"Held A leaked through focus gain");
    set(A,false); step();
    tap(A);
    check(game.atControls(),"Could not resume after focus return");
    SDL_JoystickClose(joystick);
    check(SDL_JoystickDetachVirtual(pad)==0,"Remove virtual gamepad");
    step();
    const auto key = [&](SDL_Scancode code) {
        SDL_Event e{};
        e.type = SDL_KEYDOWN;
        e.key.keysym.scancode = code;
        game.handle(e);
        step();
    };
    key(SDL_SCANCODE_RETURN);
    check(game.atControls(),"Keyboard could not resume after disconnect");
    for(int i=0;i<90;++i) step();
    key(SDL_SCANCODE_D);
    check(game.active().courier.vx > 0, "WASD quick tap lost");
    key(SDL_SCANCODE_P);
    check(!game.atControls(),"Keyboard pause failed");
    check(game.shutdown(),"Virtual pad save");
    // Simulate both SDL2 notifications after a suspend. The same paused
    // frame (including the cached backdrop and font) must survive either.
    const auto pixels = [&] {
        std::vector<Uint32> frame(width*height);
        game.draw();
        check(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,frame.data(),width*4)==0,
              "Read paused frame");
        SDL_RenderPresent(renderer);
        return frame;
    };
    const auto reference=pixels();
    const auto tick=game.active().progress.ticks;
    for (auto reset : {SDL_RENDER_TARGETS_RESET, SDL_RENDER_DEVICE_RESET}) {
        SDL_Event e{};
        e.type=reset;
        game.handle(e);
        check(!game.atControls() && game.active().progress.ticks==tick && pixels()==reference,
              "Renderer reset changed the paused frame");
    }
}
}

int main(int argc,char** argv) {
    try {
        check(argc==2,"Pass a fresh directory");
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
        SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI,"0");
        check(SDL_Init(SDL_INIT_GAMECONTROLLER)==0,"Input init");
        auto* surface=SDL_CreateRGBSurfaceWithFormat(0,width,height,32,SDL_PIXELFORMAT_ARGB8888);
        check(surface,"Gamepad test surface");
        auto* renderer=SDL_CreateSoftwareRenderer(surface);
        check(renderer,"Gamepad renderer");
        verifyPad(renderer,newVerificationDirectory(argv[1]));
        SDL_DestroyRenderer(renderer);
        SDL_FreeSurface(surface);
        SDL_Quit();
        std::cout<<"Virtual pad taps, held buttons, movement, pause, reconnect and render resets passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        SDL_Quit();
        return 1;
    }
}
