// Native ARM frontend. The scene, simulation and journal are shared with SDL3.
#define BARRELWING_SDL2
#include "../native/desktop.cpp"
#include "../native/isolated.hpp"
#include "../native/pilot.hpp"
#include <chrono>
#include <sys/resource.h>
#define BW_CAMPAIGN_MIXER
#include "volume.h"

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

static void capture(SDL_Renderer* r, const Path& file) {
    int w,h;
    check(SDL_GetRendererOutputSize(r,&w,&h)==0,"Display dimensions");
    std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> image(
        SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_ARGB8888), SDL_FreeSurface);
    check(image && SDL_RenderReadPixels(r,nullptr,image->format->format,image->pixels,image->pitch)==0,"Capture");
    check(SDL_SaveBMP(image.get(),file.c_str())==0,"Save capture");
}

static void press(Game& game, SDL_Scancode key) {
    SDL_Event e{};
    e.type=SDL_KEYDOWN;
    e.key.keysym.scancode=key;
    game.handle(e);
    check(game.step(),"Test unexpectedly exited");
}

static void probe(SDL_Renderer* r,const Path& assets,const Path& output,const Path& saves) {
    std::vector<long> frames;
    frames.reserve(9600);
    auto shot=[&](Game& game,const char* name) {
        game.draw(); capture(r,output/name); SDL_RenderPresent(r);
    };
    auto run=[&](Game& game,Input input) {
        SDL_PumpEvents();
        auto before=Clock::now();
        Buttons keys;
        keys.move=input.horizontal; keys.vertical=input.vertical;
        keys.confirm=input.jump; keys.jumpHeld=input.jumpHeld; keys.dash=input.dash;
        if (!game.advance(keys)) throw std::runtime_error("Unexpected exit");
        game.draw();
        SDL_RenderPresent(r);
        frames.push_back(std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-before).count());
    };
    auto traverse=[&](Game& game,bool flag) {
        bw::test::Pilot pilot;
        for (int i=0; i<2500; ++i) {
            const auto& c=game.active();
            if (flag ? c.progress.checkpoint!=0 : c.status==Campaign::Status::cleared) return;
            if (c.status!=Campaign::Status::playing) break;
            run(game,pilot.next(c,i,flag));
            if (i==143 && flag) shot(game,"jump.bmp");
        }
        throw std::runtime_error("Acorn Trail route failed");
    };
    {
        Game game(r,assets,saves);
        SDL_PumpEvents();
        check(game.step(),"Initial neutral frame");
        shot(game,"title.bmp");
        press(game,SDL_SCANCODE_RETURN);
        shot(game,"profiles.bmp");
        press(game,SDL_SCANCODE_RETURN);
        shot(game,"briefing.bmp");
        press(game,SDL_SCANCODE_RETURN);
        shot(game,"trail.bmp");
        traverse(game,true);
        press(game,SDL_SCANCODE_P);
        shot(game,"pause.bmp");
        check(game.shutdown(),"Checkpoint write");
    }
    {
        Journal disk(saves);
        const auto& run=disk.save.profiles[0].run;
        if (!run || !run->checkpoint || !run->coins || disk.save.profiles[1].run)
            throw std::runtime_error("Checkpoint verification failed");
    }
    {
        Game game(r,assets,saves);
        SDL_PumpEvents();
        check(game.step(),"Initial neutral frame");
        for(int i=0;i<3;++i) press(game,SDL_SCANCODE_RETURN);
        if (!game.active().progress.checkpoint) throw std::runtime_error("Checkpoint did not reload");
        shot(game,"resume.bmp");
        traverse(game,false);
        for (int i=0;i<30;++i) {
            Buttons held;
            held.confirm=(i%3==0);
            held.jumpHeld=true;
            held.move=1;
            check(game.advance(held),"Result input exited");
            if(game.active().stage.id!=1 || game.active().status!=Campaign::Status::cleared)
                throw std::runtime_error("Jump skipped the report");
        }
        Buttons moving;
        moving.move=1;
        check(game.advance(moving),"Release on report");
        shot(game,"clear.bmp");
        press(game,SDL_SCANCODE_RETURN);
        if (game.active().stage.id!=2) throw std::runtime_error("Expected Barrel Bridge");
        int tick=0;
        bw::test::pilotBridge(game.active(),[&](Input keys){
            run(game,keys);
            if (++tick==511) shot(game,"bridge.bmp");
        });
        for (int i=0;i<24;++i) check(game.advance({}),"Finish report");
        shot(game,"finish.bmp");
        press(game,SDL_SCANCODE_RETURN);
        if(game.active().stage.id!=3) throw std::runtime_error("Expected Cloudvine Drift");
        bool captured=false;
        bw::test::pilotDrift(game.active(),[&](Input keys){
            run(game,keys);
            if(!captured && game.active().courier.x>=728) {
                shot(game,"wind.bmp");
                captured=true;
            }
        },true);
        check(game.shutdown(),"Wind checkpoint write");
    }
    {
        Game game(r,assets,saves);
        SDL_PumpEvents();
        check(game.step(),"Neutral after Cloudvine save");
        for(int i=0;i<3;++i) press(game,SDL_SCANCODE_RETURN);
        if(game.active().stage.id!=3 || !game.active().progress.checkpoint)
            throw std::runtime_error("Cloudvine checkpoint did not reload");
        shot(game,"drift-resume.bmp");
        bool captured=false;
        bw::test::pilotDrift(game.active(),[&](Input keys){
            run(game,keys);
            if(!captured && game.active().courier.x>=2110) {
                shot(game,"wisp.bmp");
                captured=true;
            }
        });
        for(int i=0;i<24;++i) check(game.advance({}),"Drift report");
        shot(game,"drift.bmp");
        press(game,SDL_SCANCODE_ESCAPE);
        for(int i=0;i<2;++i) press(game,SDL_SCANCODE_DOWN);
        shot(game,"deliveries.bmp");
        auto key=[&](SDL_Scancode code){ press(game,code); };
        auto accept=[&]{key(SDL_SCANCODE_RETURN);};
        auto down=[&]{key(SDL_SCANCODE_DOWN);};
        auto back=[&]{key(SDL_SCANCODE_ESCAPE);};
        back(); back();
        check(game.atTitle(),"Campaign did not return to title");
        down(); accept(); accept();
        shot(game,"classes.bmp");
        accept(); accept();
        int classicScore=0;
        auto fly=[&](int limit) {
            for(int t=0;t<limit && game.activeSprint().hearts;++t) {
                const auto& s=game.activeSprint();
                int target=170;
                for(const auto& gate:s.gates) if(s.relative(gate.spec.x)>88*Sprint::unit) {
                    target=gate.spec.gap_y+12;
                    break;
                }
                Buttons input;
                input.confirm=s.y/Sprint::unit>target+12 && s.velocity>0;
                check(game.advance(input),"Sprint unexpectedly exited");
                if(t==260) shot(game,s.family?"family.bmp":"race.bmp");
            }
            check(game.activeSprint().passes>0 && game.activeSprint().hearts>0,"No live gate traversal");
            key(SDL_SCANCODE_P);
            const int paused=game.activeSprint().tick;
            check(game.advance({}) && paused==game.activeSprint().tick,"Sprint advanced during pause");
            key(SDL_SCANCODE_P);
            check(game.advance({}) && game.activeSprint().tick==paused+1,"Sprint failed to resume");
            key(SDL_SCANCODE_P); down(); accept();
            for(int t=0;t<25;++t) check(game.advance({}),"Report exited");
            if(!game.activeSprint().family) classicScore=game.activeSprint().score;
            shot(game,game.activeSprint().family?"family-result.bmp":"sprint-result.bmp");
            back();
            check(game.atTitle(),"Report did not return to title");
        };
        fly(430);
        // Practice uses the same inputs and report but cannot bank a score.
        accept(); accept(); down(); down(); accept(); accept();
        check(game.activeSprint().practice,"Practice mode missing");
        for(int t=0;t<900;++t) {
            const auto& s=game.activeSprint();
            Buttons input;
            input.confirm=s.y>175*Sprint::unit && s.velocity>0;
            check(game.advance(input),"Practice exited");
        }
        check(game.activeSprint().passes>0 && game.activeSprint().hearts==3,"Practice traversal");
        key(SDL_SCANCODE_P); down(); accept();
        for(int t=0;t<25;++t) check(game.advance({}),"Practice report");
        back();
        check(game.atTitle(),"Practice did not return to title");
        down(); accept(); accept();
        accept();
        check(game.inCode(),"Invalid family code accepted");
        const std::string code="000V8C";
        for(int i=0;i<6;++i) {
            if(i) key(SDL_SCANCODE_RIGHT);
            const int n=std::string_view(barrelwing::challenge_alphabet()).find(code[i]);
            for(int j=0;j<n;++j) key(SDL_SCANCODE_UP);
        }
        shot(game,"code.bmp");
        accept();
        check(!game.inCode() && game.activeSprint().family && game.activeSprint().category==1 &&
              game.activeSprint().seed==27,"BW1 code did not select Gale");
        shot(game,"ready.bmp");
        accept(); fly(300);
        down(); accept(); accept();
        shot(game,"brawl-setup.bmp");
        down(); key(SDL_SCANCODE_RIGHT); key(SDL_SCANCODE_P);
        for(int i=0;i<110;++i) check(game.advance({}),"Brawl start");
        shot(game,"brawl.bmp");
        key(SDL_SCANCODE_P);
        int tickBefore=game.activeBrawl().ticks;
        check(game.advance({}) && game.activeBrawl().ticks==tickBefore,"Paused Brawl changed");
        key(SDL_SCANCODE_P);
        for(int i=0;i<12000 && game.activeBrawl().winner<0;++i) {
            Buttons k;
            k.move=-1;
            check(game.advance(k),"Brawl exited");
        }
        check(game.activeBrawl().winner==1,"Stock result");
        for(int i=0;i<26;++i) check(game.advance({}),"Brawl report");
        shot(game,"verdict.bmp");
        back(); down(); accept();
        shot(game,"scoreboard.bmp");
        key(SDL_SCANCODE_RIGHT);
        shot(game,"courses.bmp");
        back(); down(); accept();
        accept(); down(); accept();
        SDL_DisplayMode display{};
        if (auto* window=SDL_RenderGetWindow(r)) SDL_GetCurrentDisplayMode(SDL_GetWindowDisplayIndex(window),&display);
        game.metrics(0,display.refresh_rate);
        shot(game,"controls.bmp");
        check(game.shutdown(),"Result write");
        Journal records(saves);
        check(records.save.profiles[0].losses==1 && records.save.profiles[0].setup.player==1 &&
            records.save.showFps && records.save.swapAttack,"Brawl and settings reload");
        check(classicScore>0 && records.save.profiles[0].sprintBest[0]==classicScore,"Practice changed a ranked score");
    }
    Journal disk(saves);
    const auto& profile=disk.save.profiles[0];
    if (!profile.bridgeUnlocked || !profile.bestScore || !profile.bridgeBest || !profile.best(3) || profile.run || !profile.sprintBest[0] || profile.sprintBest[1] || !profile.courseBest(55))
        throw std::runtime_error("Incomplete campaign journal");
    rusage stats{};
    getrusage(RUSAGE_SELF,&stats);
    std::sort(frames.begin(),frames.end());
    auto percentile=[&](size_t p){return frames[(frames.size()*p+99)/100-1];};
    std::cout<<"PASS "<<frames.size()<<" active step+draw+present us p50 "<<percentile(50)<<" p95 "<<percentile(95)
             <<" p99 "<<percentile(99)<<" max "<<frames.back()<<" peak KiB "<<stats.ru_maxrss<<std::endl;
}

static void play(SDL_Renderer* renderer,const Path& assets,const Path& saves,bool measure=false) {
    Game game(renderer,assets,saves);
    bw::test::Pilot pilot;
    int ticks=0,doubles=0,resets=0;
    std::vector<long> periods;
    if (measure) {
        periods.reserve(2500);
        SDL_PumpEvents();
        check(game.step(),"Neutral frame");
        for (int i=0;i<3;++i) press(game,SDL_SCANCODE_RETURN);
    }
    // Pacing checks run entirely on the host and need no mixer device.
    auto volume=measure ? Volume{.fd=-1,.level=-1} : mixer();
    auto expiry=Clock::time_point::min();
    const auto interval=1s/60.0;
    auto next=Clock::now();
    auto last=next, sample=next;
    int frames=0;
    SDL_DisplayMode display{};
    SDL_GetCurrentDisplayMode(SDL_GetWindowDisplayIndex(SDL_RenderGetWindow(renderer)),&display);
    game.metrics(0,display.refresh_rate);
    SDL_Log("Display %d x %d at %d Hz",display.w,display.h,display.refresh_rate);
    bool running=true;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type==SDL_QUIT) { running=!game.shutdown(); break; }
            game.handle(event);
        }
        if (!running) break;
        const auto now=Clock::now();
        if (now-next>interval*4) { next=now; ++resets; }
        int updates=0;
        while (running && now>=next) {
            ++updates;
            if (measure) {
                if (ticks>=2500) throw std::runtime_error("Pacing route timed out");
                const auto input=pilot.next(game.active(),ticks++,true);
                Buttons keys;
                keys.move=input.horizontal; keys.vertical=input.vertical;
                keys.confirm=input.jump; keys.jumpHeld=input.jumpHeld; keys.dash=input.dash;
                running=game.advance(keys);
            } else running=game.step();
            next+=std::chrono::duration_cast<Clock::duration>(interval);
            if (measure && game.active().progress.checkpoint) break;
        }
        if (running) {
            if(now-sample>=1s) {
                game.metrics(int(std::round(frames/std::chrono::duration<double>(now-sample).count())),display.refresh_rate);
                frames=0;
                sample=now;
            }
            ++frames;
            game.draw(float(1-(next-now)/interval));
            if (changed(&volume)) expiry=now+1500ms;
            if (now<expiry) {
                SDL_SetRenderDrawColor(renderer,8,18,35,240);
                SDL_Rect panel{116,80,248,24};
                SDL_RenderFillRect(renderer,&panel);
                SDL_SetRenderDrawColor(renderer,48,76,107,255);
                SDL_Rect track{126,88,228,8};
                SDL_RenderFillRect(renderer,&track);
                SDL_SetRenderDrawColor(renderer,101,231,202,255);
                track.w=228*volume.level/100;
                SDL_RenderFillRect(renderer,&track);
            }
            SDL_RenderPresent(renderer);
            if (measure) {
                const auto present=Clock::now();
                if (ticks>updates)
                    periods.push_back(std::chrono::duration_cast<std::chrono::microseconds>(present-last).count());
                last=present;
                doubles+=updates>1;
                if (game.active().progress.checkpoint) break;
            }
            std::this_thread::sleep_until(next);
        }
    }
    if(volume.fd>=0) close(volume.fd);
    if (measure) {
        if (periods.size()<100 || !game.active().progress.checkpoint || !game.shutdown())
            throw std::runtime_error("Incomplete pacing run");
        std::sort(periods.begin(),periods.end());
        const auto n=periods.size();
        std::cout<<"PACE ticks "<<ticks<<" periods "<<n<<" multi "<<doubles<<" resets "<<resets
            <<" us p50 "<<periods[n/2]<<" p95 "<<periods[n*95/100]<<" p99 "<<periods[n*99/100]
            <<" max "<<periods.back()<<std::endl;
    }
}

int main(int argc,char** argv) {
    try {
        const bool pace=argc==4 && std::string_view(argv[3])=="--pace";
        const bool headless=argc==4 && std::string_view(argv[3])=="--verify-surface";
        const bool test=headless || ((argc==4 || argc==5) && std::string_view(argv[3])=="--verify");
        if (!test && !pace && argc!=1 && argc!=3) throw std::runtime_error("Pass content and save directory or content and new directory --verify, --verify-surface or --pace");
        check(SDL_Init(headless ? SDL_INIT_EVENTS : SDL_INIT_VIDEO|SDL_INIT_GAMECONTROLLER)==0,"SDL");
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"nearest");
        SDL_Window* window=nullptr;
        SDL_Renderer* renderer=nullptr;
        std::unique_ptr<SDL_Surface,decltype(&SDL_FreeSurface)> surface(nullptr,SDL_FreeSurface);
        if (headless) {
            // The Tekko SDL2 library only has physical video backends.
            // QEMU can exercise the same executable using a memory surface.
            surface.reset(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888));
            check(surface!=nullptr,"Create verification surface");
            renderer=SDL_CreateSoftwareRenderer(surface.get());
        } else {
            SDL_ShowCursor(SDL_DISABLE);
            window=SDL_CreateWindow("Barrelwing",0,0,640,480,SDL_WINDOW_FULLSCREEN_DESKTOP);
            check(window,"Open display");
            renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC);
            if (!renderer) renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
        }
        check(renderer,"Renderer");
        if (test && !headless && std::string_view(SDL_GetCurrentVideoDriver())=="dummy") SDL_RenderSetVSync(renderer,0);
        SDL_RendererInfo info{};
        SDL_GetRendererInfo(renderer,&info);
        std::cout<<"Renderer "<<info.name<<" flags "<<info.flags<<std::endl;
        check(SDL_RenderSetLogicalSize(renderer,width,height)==0,"Set game viewport");
        SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
        if (pace) play(renderer,argv[1],newVerificationDirectory(argv[2])/"saves",true);
        else if(test) {
            const Path output=newVerificationDirectory(argv[2]);
            Path saves=output/"saves";
            if (argc==5) {
                // FAT cannot enforce chmod. Reserve an exclusive new child for this test.
                auto pattern=(std::filesystem::canonical(argv[4])/"bw-check-XXXXXX").string();
                if (!mkdtemp(pattern.data())) throw std::runtime_error("Create card test directory");
                saves=pattern;
                std::cout<<"Test journal "<<saves.filename().string()<<std::endl;
            }
            probe(renderer,argv[1],output,saves);
        }
        else if(argc==1) play(renderer,{},"/home/player/.local/bw-saves");
        else play(renderer,argv[1],argv[2]);
        SDL_DestroyRenderer(renderer);
        if (window) SDL_DestroyWindow(window);
        surface.reset();
        SDL_Quit();
        return 0;
    } catch (const std::exception& error) {
        std::cerr<<error.what()<<std::endl;
        SDL_Quit();
        return 1;
    }
}
