// Offscreen walk through the actual Tekko menus, journal, renderer, and
// input mapping. This never ships in the handheld game.
#define BARRELWING_SDL2
#define BARRELWING_FRONTEND_TEST
#include "../native/desktop.cpp"
#include "../native/isolated.hpp"
#include "route-pilot.hpp"

#include <set>

namespace {
struct Tour {
    SDL_Renderer* renderer;
    Path output;
    bool pictures;
    std::unique_ptr<Game> game;
    std::set<std::string> seen;
    int frames = 0, deliveries = 0, gems = 0, bosses = 0;
    static constexpr Buttons accept{.confirm=true}, back{.back=true}, down{.down=true};

    void input(const Buttons& keys = {}) { check(game->advance(keys), "Premature exit in tour"); }
    void wait(int ticks) { for (int i=0; i<ticks; ++i) input(); }
    void draw(const std::string& label = {}) {
        if (!label.empty() && !seen.insert(label).second) return;
        game->draw(.5f);
        ++frames;
        if (pictures && !label.empty()) {
            int w,h;
            check(SDL_GetRendererOutputSize(renderer,&w,&h)==0, "Read viewport size");
            std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> image(
                SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_ARGB8888),SDL_FreeSurface);
            check(image!=nullptr, "Create capture");
            check(SDL_RenderReadPixels(renderer,nullptr,image->format->format,image->pixels,image->pitch) == 0, "Read frame");
            const auto* pixels = static_cast<const Uint32*>(image->pixels);
            check(std::any_of(pixels,pixels+w*h,[&](Uint32 p){return (p^pixels[0])&0xffffff;}), "Blank frame");
            check(SDL_SaveBMP(image.get(),(output/(label+".bmp")).c_str()) == 0,"Save frame");
        }
        SDL_RenderPresent(renderer);
    }
    void boot() {
        game = std::make_unique<Game>(renderer, Path{}, output/"saves");
        input();
        input(accept);
        draw("players-"+std::to_string(deliveries));
        input(accept);
    }
    void close() {
        check(game->shutdown(), "Tour save");
        game.reset();
    }
    void verifyDisk() {
        Journal reader(output/"saves");
        const auto& p = reader.save.profiles[0];
        check(!reader.failed() && !p.run, "Finished run still active");
        check(p.cleared() == deliveries && int(p.stamps.size()) == deliveries && p.gemTotal() == gems, "Lost campaign progress");
        for (int i=0; i<deliveries; ++i) {
            const int id = content::stages[i].id;
            check(p.best(id) && p.awards(id).time, "Missing score or time");
        }
        for (int i : {1,2}) {
            const auto& other = reader.save.profiles[i];
            check(other.cleared()==0 && !other.run && other.gemTotal()==0, "Profile mixup");
        }
    }
    void verifyRetry() {
        // Only obstruct a fresh scratch path. This works even when file
        // permissions alone cannot force a failed save.
        const auto path = output/"blocked";
        std::ofstream(path) << "sentinel";
        game = std::make_unique<Game>(renderer, Path{}, path/"saves");
        input(); input(accept); input(accept); input(accept);
        input({.move=1});
        wait(36);
        const auto ticks = game->active().progress.ticks;
        input({.pause=true}); input(down); input(accept);
        check(game->atRecovery(), "Save failure did not open recovery");
        draw("save-failed");
        input({.up=true}); draw("save-warning");
        input(back);
        check(!game->atRecovery() && !game->atControls(), "Back did not preserve Pause");
        draw("save-unavailable");
        input(accept);
        check(game->atRecovery(), "Save failure dismissed without a retry");
        std::filesystem::rename(path,output/"sentinel");
        input(accept);
        check(game->atTitle() && !game->atRecovery(), "Retry did not save and return to title");
        close();
        game = std::make_unique<Game>(renderer, Path{}, path/"saves");
        input(); input(accept); input(accept); input(accept);
        check(game->atControls() && game->active().progress.ticks==ticks, "Lost the run during save recovery");
        close();
        std::cout<<"Save failure, cancel, retry and resume passed\n";
    }
    void verifyContinue() {
        // Walk into the pit past the flag repeatedly, then close on the
        // defeat report. A restart must offer the same Continue as A.
        game = std::make_unique<Game>(renderer, Path{}, output/"continues");
        input(); input(accept); input(accept); input(accept);
        test::RoutePilot pilot;
        for (int tick=0; tick<2500 && game->atControls(); ++tick) {
            const auto& c = game->active();
            const auto k = c.progress.checkpoint ? Input{.horizontal=1} : pilot.next(c);
            input({.confirm=k.jump,.jumpHeld=k.jumpHeld,.dash=k.dash,.move=k.horizontal,.vertical=k.vertical});
        }
        check(game->active().status==Campaign::Status::gameOver, "Pit failed to end run");
        const auto lost = game->active().progress;
        check(lost.checkpoint && lost.score && !lost.collected.empty(), "No flag in defeat test");
        wait(25);
        draw("out-of-lives");
        close();
        game = std::make_unique<Game>(renderer, Path{}, output/"continues");
        input(); input(accept); input(accept); input(accept);
        check(game->atControls(), "Failed to restart after a defeat");
        const auto& resumed = game->active().progress;
        check(resumed.checkpoint==lost.checkpoint && resumed.deaths==lost.deaths && resumed.hearts==3 &&
              resumed.lives==3 && resumed.collected==lost.collected && !resumed.score, "Defeat lost progress on exit");
        wait(360);
        check(game->active().progress.ticks == lost.ticks, "Restored checkpoint advanced before input");
        draw("continued");
        close();
        std::cout<<"Continue at the flag after quitting on defeat passed\n";
    }
    void inspect(const Campaign& c) {
        if (c.progress.ticks==9) {
            draw();
            input({.pause=true});
            draw();
            input({.pause=true});
        }
        if (c.progress.ticks % 240 == 0) draw();
        if (c.gateHint()==Campaign::GateHint::rise) draw("gate-rise");
        if (c.gateHint()==Campaign::GateHint::dip) draw("gate-dip");
        if (const auto* ladder = c.currentLadder()) {
            const float d = c.courier.y-ladder->y;
            if (d > 48 && d < ladder->parameter - 22)
                draw("climbing-"+std::string(c.stage.theme));
        }
        if (c.stage.resident>=0 && c.exitReady()) {
            const auto& door = test::RoutePilot::door(c);
            if (std::abs(c.courier.x-door.x)<104 && std::abs(c.courier.y-door.y)<46)
                draw("porch-"+std::to_string(c.stage.id));
        }
        for (const auto& e : c.cues) {
            if (e.cue==Campaign::Cue::magic && c.pickup=="nova") draw("nova-start");
            if (e.cue==Campaign::Cue::block) draw("shield-hit");
            if (e.cue==Campaign::Cue::land) draw("landing");
            if (e.cue==Campaign::Cue::stomp && !c.baron.active()) draw("smash");
        }
        if (c.dashing() && c.courier.grounded) draw("dash-floor");
        if (c.progress.ticks % 13) return;
        const auto& stage = c.stage;
        for (const auto& barrel : c.barrels) {
            const float dx = std::abs(barrel.x-c.courier.x);
            if (dx>54 && dx<145 && std::abs(barrel.y-c.courier.y)<46)
                draw("barrel-"+std::string(barrel.variant));
        }
        if (c.progress.ticks == 260) {
            if (stage.route==Route::descent) draw("descent");
            if (stage.route==Route::post) draw("mail");
            if (stage.chapter>1) draw(std::string(stage.theme)+"-chapter-"+std::to_string(stage.chapter));
        }
        if (c.channel() && stage.chapter>1 && c.courier.x>c.channel()->left+140)
            draw(std::string(stage.theme)+"-wind");
        if (c.baron.active()) {
            const auto& b = c.baron;
            if (b.vulnerable()) draw("boss-open");
            if (b.state == Baron::State::warning) draw("boss-warn-"+std::to_string(int(b.attack)));
            if (b.state == Baron::State::attack && b.timer <= 33) draw("boss-attack-"+std::to_string(int(b.attack)));
        }
        for (const auto& e : c.entities) {
            const auto& o=e.object;
            if (e.removed || std::abs(e.x-c.courier.x)>120 || std::abs(e.y-c.courier.y)>105) continue;
            switch (o.kind) {
            case ObjectKind::mover: draw(o.name=="x" ? "ferry" : "lift"); break;
            case ObjectKind::spring: if (e.timer) draw("spring"); break;
            case ObjectKind::lever: draw("lantern"); break;
            case ObjectKind::letter: draw("letter"); break;
            case ObjectKind::spikes: draw("spikes"); break;
            case ObjectKind::conveyor: draw("belt"); break;
            case ObjectKind::updraft: draw("updraft"); break;
            case ObjectKind::enemy:
                if (e.timer>0) draw(std::string(o.name)+"-warn");
                if (o.name == "gator") draw("guard");
                break;
            case ObjectKind::steam: case ObjectKind::lightning:
                draw((o.kind == ObjectKind::steam ? "steam-" : "lightning-") +
                     std::to_string(int(weatherPhase(o,c.progress.ticks))));
                break;
            default: break;
            }
        }
    }
    void run() {
        verifyRetry();
        verifyContinue();
        boot();
        const int count=std::size(content::stages);
        check(count==240 && game->routeSelection()==0,"Fresh campaign selection");
        draw("first-page");
        input({.cursorStep=1}); input(accept);
        check(game->routeSelection()==1, "Locked delivery started");
        draw("locked");
        for (int i=0; i<9; ++i) input({.altHit=true});
        input();
        check(game->routeSelection()==1+content::perChapter, "Y page or held button");
        input({.hit=true});
        check(game->routeSelection()==1, "X page");
        input({.pause=true});
        check(game->routeSelection()==0, "Jump to frontier");
        input(accept);
        bool testedResume=false;
        for (int i=0; i<count; ++i) {
            const auto& stage=content::stages[i];
            check(game->atControls() && game->active().stage.id==stage.id,"Wrong stage or menu transition");
            const auto idle = game->active().progress.ticks;
            for (int j = 0; j < 360; ++j) input({.jumpHeld=true});
            check(game->active().progress.ticks == idle && !game->active().progress.damage, "Unsafe idle start");
            test::RoutePilot pilot;
            const int limit=60*std::max(90,stage.par*2);
            for (int step=0; step<limit && game->atControls(); ++step) {
                const auto& active=game->active();
                inspect(active);
                if (!testedResume && active.stage.route==Route::post && active.lettersLeft()<3 && active.progress.checkpoint) {
                    const Snapshot before=active.progress;
                    const auto letters=active.lettersLeft();
                    input({.pause=true}); wait(100); draw("mail-tip");
                    check(game->active().progress.ticks==before.ticks, "Pause advanced the delivery");
                    close();
                    boot();
                    draw("resume");
                    input(down); input(down); input(accept);
                    check(game->routeSelection()==i, "Saved stage selection");
                    input({.cursorStep=-1}); input(accept); draw("replace");
                    input(accept);
                    check(game->routeSelection()==i-1, "Confirmation did not keep the delivery");
                    input(back); input(accept);
                    const auto& after=game->active().progress;
                    check(after.stageId==stage.id && after.ticks==before.ticks && after.checkpoint==before.checkpoint &&
                        after.collected==before.collected && after.defeated==before.defeated && after.score==before.score &&
                        after.damage==before.damage && game->active().lettersLeft()==letters,"Mail hunt did not resume");
                    testedResume=true;
                    pilot={};
                    continue;
                }
                const auto k=pilot.next(active);
                input({.confirm=k.jump,.jumpHeld=k.jumpHeld,.dash=k.dash,.move=k.horizontal,.vertical=k.vertical});
            }
            const auto& c=game->active();
            if (c.status!=Campaign::Status::cleared)
                throw std::runtime_error("Tour failed at "+std::string(stage.title));
            check(game->atEnding()==(i==count-1), "Early or missing ending");
            bosses += stage.bossPhase>0;
            gems += std::popcount(c.gemMask());
            ++deliveries;
            if (game->atEnding()) {
                wait(64); draw("ending"); input(accept);
            }
            wait(25);
            if (stage.resident>=0 && deliveries%content::perChapter)
                draw("customer-"+std::to_string(stage.id));
            if (deliveries%content::perChapter==0) {
                draw("chapter-"+std::to_string(stage.chapter));
                if (stage.chapter%4==0 || deliveries==count) {
                    close();
                    verifyDisk();
                    std::cout<<"Reloaded "<<deliveries<<" deliveries, "<<gems<<" gems"<<std::endl;
                    boot();
                    check(game->routeSelection()==std::min(deliveries,count-1),"Lost next stage on restart");
                    draw("map-"+std::to_string(deliveries));
                }
            }
            if (deliveries<count) input(accept);
        }
        check(testedResume && bosses==5,"Incomplete campaign coverage");
        for (const auto& stage : content::stages) if (stage.resident >= 0)
            check(seen.contains("porch-"+std::to_string(stage.id)),"Missed a resident at the door");
        for (const auto name : {"nova-start","shield-hit","landing","smash","dash-floor",
                                "drake-warn","wisp-warn","diver-warn","boss-open"})
            check(seen.contains(name),"Missing effect or enemy warning");
        check(seen.contains("gate-dip") && seen.contains("gate-rise") &&
              seen.contains("climbing-factory"), "Missing movement poses");
        for (int i=count-1; i>=0; --i) {
            check(game->routeSelection()==i, "Incorrect map cell");
            draw();
            input({.cursorStep=-1});
        }
        input({.pause=true});
        for (int i=1; i<int(std::size(content::chapters)); ++i) {
            input({.hit=true}); input();
            draw("book-"+std::to_string(i));
        }
        check(game->routeSelection()==content::perChapter-1, "Chapter navigation");
        input(back); input(back);
        check(game->atTitle(), "Map back did not return to title");
        for (int i=0;i<4;++i) input(down);
        input(accept); draw("records");
        input(accept); draw("album");
        input(down); draw("blank-album");
        input({.up=true}); input(accept);
        input({.cursorStep=-1}); draw("final-best");
        for (int i=1; i<int(std::size(content::chapters)); ++i) {
            input({.cursorStep=-1});
            draw();
        }
        input(back);
        close();
        verifyDisk();
        std::cout<<"Tekko tour passed "<<deliveries<<" deliveries, "<<bosses<<" boss fights, "<<frames<<" rendered frames\n";
    }
};
}

int main(int argc, char** argv) {
    try {
        const bool gles = argc==3 && std::string_view(argv[2])=="--gles";
        check(argc==2 || gles || (argc==3 && std::string_view(argv[2])=="--capture"),
              "Pass a new test directory and optional --capture or --gles");
        SDL_Surface* surface = nullptr;
        SDL_Window* window = nullptr;
        SDL_Renderer* renderer = nullptr;
        if (gles) {
            // Use the same 4:3 enlargement and graphics API as the panel.
            // No window manager, physical display or controller is needed.
            SDL_setenv("SDL_VIDEODRIVER","offscreen",1);
            SDL_setenv("SDL_RENDER_DRIVER","opengles2",1);
            check(SDL_Init(SDL_INIT_VIDEO)==0,"Offscreen video");
            window=SDL_CreateWindow("Barrelwing test",0,0,640,480,SDL_WINDOW_HIDDEN);
            check(window,"Offscreen display");
            renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_TARGETTEXTURE);
            SDL_RendererInfo info{};
            check(renderer && SDL_GetRendererInfo(renderer,&info)==0 &&
                  std::string_view(info.name)=="opengles2","GLES renderer");
            check(SDL_RenderSetLogicalSize(renderer,width,height)==0,"Logical size");
            std::cout<<"Offscreen OpenGL ES 2 at 640x480\n";
        } else {
            check(SDL_Init(SDL_INIT_EVENTS)==0,"SDL");
            surface=SDL_CreateRGBSurfaceWithFormat(0,width,height,32,SDL_PIXELFORMAT_ARGB8888);
            check(surface,"Surface");
            renderer=SDL_CreateSoftwareRenderer(surface);
        }
        check(renderer,"Renderer");
        SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
        Tour{renderer,newVerificationDirectory(argv[1]),argc==3}.run();
        SDL_DestroyRenderer(renderer);
        if (surface) SDL_FreeSurface(surface);
        if (window) SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
    } catch (const std::exception& error) {
        std::cerr<<error.what()<<std::endl;
        SDL_Quit();
        return 1;
    }
}
