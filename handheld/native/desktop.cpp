#ifdef BARRELWING_SDL2
#include <SDL.h>
#include <memory>
#include "font.inc"
#include <stdexcept>
#include <string_view>
#include <sstream>
#include "resources.inc"

#else
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#endif

#include "../tekko/presentation.hpp"
#include "acorn_trail.hpp"
#include "cloudvine.hpp"
#include "journal.hpp"
#include "sprint.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unordered_map>

namespace {
using namespace bw;
using Path = std::filesystem::path;
constexpr int width = 480, height = 360;
constexpr SDL_Color cream{244, 230, 200, 255}, gold{240, 192, 96, 255}, cyan{159, 245, 255, 255};

void check(bool ok, const char* operation) {
    if (!ok) throw std::runtime_error(std::string(operation) + ": " + SDL_GetError());
}

class Art {
    struct Image { SDL_Texture* texture; float w, h; int frames; };
    SDL_Renderer* renderer;
    std::unordered_map<std::string_view, Image> images;
public:
    Art(SDL_Renderer* renderer, const Path& directory) : renderer(renderer) {
        for (const auto& spec : content::textures) {
#ifdef BARRELWING_SDL2
            (void)directory;
            std::istringstream file{std::string(resource(std::string(spec.key)+".rgba"))};
#else
            std::ifstream file(directory / (std::string(spec.key) + ".rgba"), std::ios::binary);
#endif
            std::array<unsigned char, 8> header{};
            file.read(reinterpret_cast<char*>(header.data()), header.size());
            auto dimension = [&](int at) {
                return unsigned(header[at]) | (unsigned(header[at + 1]) << 8) | (unsigned(header[at + 2]) << 16) | (unsigned(header[at + 3]) << 24);
            };
            const auto w = dimension(0), h = dimension(4);
            if (!file || !w || !h || w > 4096 || h > 4096) throw std::runtime_error(std::string("Unreadable image ") + spec.key);
            std::vector<char> pixels(w * h * 4);
            if (!file.read(pixels.data(), pixels.size())) throw std::runtime_error(std::string("Truncated image ") + spec.key);
            auto* texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
            check(texture, "Create texture");
            const auto result = SDL_UpdateTexture(texture, nullptr, pixels.data(), w * 4);
#ifdef BARRELWING_SDL2
            check(result == 0, "Upload texture");
#else
            check(result, "Upload texture");
#endif
            SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
#ifdef BARRELWING_SDL2
            SDL_SetTextureScaleMode(texture, SDL_ScaleModeNearest);
#else
            SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
#endif
            images.emplace(spec.key, Image{texture, float(spec.frameWidth), float(spec.frameHeight), spec.frames});
        }
    }
    ~Art() { for (auto& entry : images) SDL_DestroyTexture(entry.second.texture); }

    void tint(std::string_view key, SDL_Color color) {
        auto* texture = images.at(key).texture;
        SDL_SetTextureColorMod(texture,color.r,color.g,color.b);
        SDL_SetTextureAlphaMod(texture,color.a);
    }
    void draw(std::string_view key, float x, float y, float w, float h, int frame = 0, bool flip = false) const {
        const auto& image = images.at(key);
        const SDL_FRect source{float(frame % image.frames) * image.w, 0, image.w, image.h};
        const SDL_FRect destination{std::round(x), std::round(y), w, h};
#ifdef BARRELWING_SDL2
        const SDL_Rect crop{int(source.x),0,int(source.w),int(source.h)};
        SDL_RenderCopyExF(renderer,image.texture,&crop,&destination,0,nullptr,flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
#else
        SDL_RenderTextureRotated(renderer, image.texture, &source, &destination, 0, nullptr, flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
#endif
    }
    void sprite(std::string_view key, float x, float bottom, int frame = 0) const {
        const auto& image = images.at(key);
        draw(key, x - image.w / 2, bottom - image.h, image.w, image.h, frame);
    }
    void tile(std::string_view key, float x, float y, float w, float h) const {
        const SDL_FRect destination{std::round(x), std::round(y), w, h};
#ifdef BARRELWING_SDL2
        const auto& image = images.at(key);
        for (int j=0; j<h && destination.y+j<height; j+=int(image.h)) {
            if (destination.y+j+image.h<=0) continue;
            for (int i=0; i<w && destination.x+i<width; i+=int(image.w)) {
                if (destination.x+i+image.w<=0) continue;
                SDL_Rect crop{0,0,int(std::min(image.w,w-i)),int(std::min(image.h,h-j))};
                SDL_FRect dst{destination.x+i,destination.y+j,float(crop.w),float(crop.h)};
                SDL_RenderCopyF(renderer,image.texture,&crop,&dst);
            }
        }
#else
        SDL_RenderTextureTiled(renderer, images.at(key).texture, nullptr, 1, &destination);
#endif
    }
};

#ifdef BARRELWING_SDL2
#include "../tekko/audio.hpp"
#else
class Audio {
    struct Sample { SDL_AudioStream* stream = nullptr; Uint8* wave = nullptr; Uint32 bytes = 0; };
    Path directory;
    SDL_AudioDeviceID device = 0;
    SDL_AudioStream* music = nullptr;
    std::ifstream score;
    std::string_view trackName;
    std::array<Sample, std::size(content::cues)> effects{};
    bool muted = false;
public:
    explicit Audio(const Path& directory) : directory(directory) {
        device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
        if (!device) { SDL_Log("Audio output unavailable: %s", SDL_GetError()); return; }
        const SDL_AudioSpec input{SDL_AUDIO_S16LE, 1, 22050};
        music = SDL_CreateAudioStream(&input, nullptr);
        check(music && SDL_BindAudioStream(device, music), "Bind music");
        SDL_SetAudioStreamGain(music, 0.38f);
        for (std::size_t i = 0; i < effects.size(); ++i) {
            auto& effect = effects[i];
            SDL_AudioSpec spec{};
            const auto file = directory / (std::string(content::cues[i]) + ".wav");
            check(SDL_LoadWAV(file.string().c_str(), &spec, &effect.wave, &effect.bytes), "Load sound effect");
            effect.stream = SDL_CreateAudioStream(&spec, nullptr);
            check(effect.stream && SDL_BindAudioStream(device, effect.stream), "Bind sound effect");
            SDL_SetAudioStreamGain(effect.stream, 0.55f);
        }
    }
    ~Audio() {
        if (music) SDL_DestroyAudioStream(music);
        for (auto& effect : effects) {
            if (effect.stream) SDL_DestroyAudioStream(effect.stream);
            SDL_free(effect.wave);
        }
        if (device) SDL_CloseAudioDevice(device);
    }
    void play(Campaign::Cue cue) {
        auto& effect = effects[static_cast<std::size_t>(cue)];
        if (effect.stream) {
            SDL_ClearAudioStream(effect.stream);
            SDL_PutAudioStreamData(effect.stream, effect.wave, effect.bytes);
        }
    }
    void track(std::string_view name) {
        if (!music || trackName == name) return;
        trackName = name;
        score.close();
        score.clear();
        SDL_ClearAudioStream(music);
        score.open(directory / (std::string(name) + ".pcm"), std::ios::binary);
        if (!score) throw std::runtime_error("Unreadable music " + std::string(name));
    }
    void update() {
        if (!music || !score.is_open()) return;
        std::array<char, 4096> bytes{};
        while (SDL_GetAudioStreamQueued(music) < 11025) {
            score.read(bytes.data(), bytes.size());
            const auto count = score.gcount();
            if (count > 0 && !SDL_PutAudioStreamData(music, bytes.data(), static_cast<int>(count))) break;
            if (!score) {
                score.clear();
                score.seekg(0);
                if (!count) break;
            }
        }
    }
    void toggleMute() {
        muted = !muted;
        if (device) SDL_SetAudioDeviceGain(device, muted ? 0.0f : 1.0f);
    }
};

#endif

struct Buttons {
    bool confirm = false, back = false, pause = false, up = false, down = false, jumpHeld = false, dash = false, mute = false;
    float move = 0, vertical = 0;
    int cursorStep=0;
    bool hit=false, altHit=false;
};

#ifdef BARRELWING_SDL2
#include "../tekko/controls.hpp"
#else
class Controls {
    SDL_Gamepad* pad = nullptr;
    Buttons edges;
    bool ready = false, analog = false;
    std::array<bool, 5> previous{};
    bool pressed(SDL_GamepadButton which) const { return SDL_GetGamepadButton(pad, which); }
public:
    ~Controls() { if (pad) SDL_CloseGamepad(pad); }
    bool removed(const SDL_Event& event) const {
        return pad && event.type == SDL_EVENT_GAMEPAD_REMOVED && event.gdevice.which == SDL_GetGamepadID(pad);
    }
    bool connected() const { return pad != nullptr; }
    void handle(const SDL_Event& event) {
        if (event.type == SDL_EVENT_GAMEPAD_ADDED && !pad) {
            pad = SDL_OpenGamepad(event.gdevice.which);
            ready = false;
            previous = {};
        }
        if (event.type == SDL_EVENT_GAMEPAD_REMOVED && pad && event.gdevice.which == SDL_GetGamepadID(pad)) {
            SDL_CloseGamepad(pad);
            pad = nullptr;
            ready = analog = false;
            previous = {};
            edges = {};
            int count = 0;
            auto ids = SDL_GetGamepads(&count);
            for (int i = 0; i < count && !pad; ++i)
                if (ids[i] != event.gdevice.which) pad = SDL_OpenGamepad(ids[i]);
            SDL_free(ids);
        }
        if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) { ready = false; edges = {}; }
        if (event.type != SDL_EVENT_KEY_DOWN || event.key.repeat) return;
        switch (event.key.scancode) {
        case SDL_SCANCODE_RETURN: case SDL_SCANCODE_SPACE: edges.confirm = true; break;
        case SDL_SCANCODE_ESCAPE: edges.back = true; break;
        case SDL_SCANCODE_K: edges.hit=edges.altHit=true; break;
        case SDL_SCANCODE_J: edges.dash = true; break;
        case SDL_SCANCODE_P: edges.pause = true; break;
        case SDL_SCANCODE_UP: case SDL_SCANCODE_W: edges.up = true; break;
        case SDL_SCANCODE_DOWN: case SDL_SCANCODE_S: edges.down = true; break;
        case SDL_SCANCODE_LEFT: edges.cursorStep=-1; break;
        case SDL_SCANCODE_RIGHT: edges.cursorStep=1; break;
        case SDL_SCANCODE_M: edges.mute = true; break;
        default: break;
        }
    }
    Buttons take(bool playing) {
        Buttons result = edges;
        edges = {};
        const bool* keys = SDL_GetKeyboardState(nullptr);
        result.hit |= keys[SDL_SCANCODE_K]; result.altHit |= keys[SDL_SCANCODE_K];
        result.jumpHeld = keys[SDL_SCANCODE_SPACE];
        result.move = float(keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_D]) - float(keys[SDL_SCANCODE_LEFT] || keys[SDL_SCANCODE_A]);
        result.vertical = float(keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_S]) - float(keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W]);
        if (!pad) return result;
        const bool south = pressed(SDL_GAMEPAD_BUTTON_SOUTH), east = pressed(SDL_GAMEPAD_BUTTON_EAST), start = pressed(SDL_GAMEPAD_BUTTON_START);
        const float x = float(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX)) / 32768.0f;
        const float y = float(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY)) / 32768.0f;
        const bool up = pressed(SDL_GAMEPAD_BUTTON_DPAD_UP) || y < -0.52f;
        const bool down = pressed(SDL_GAMEPAD_BUTTON_DPAD_DOWN) || y > 0.52f;
        const float dpad = float(pressed(SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) - float(pressed(SDL_GAMEPAD_BUTTON_DPAD_LEFT));
        if (!ready) {
            ready = !south && !east && !start && !up && !down && !dpad && std::abs(y) < 0.18f && std::abs(x) < 0.18f;
            return result;
        }
        result.hit |= pressed(SDL_GAMEPAD_BUTTON_WEST);
        result.altHit |= pressed(SDL_GAMEPAD_BUTTON_NORTH);
        result.confirm |= south && !previous[0];
        if (playing) result.dash |= east && !previous[1];
        else result.back |= east && !previous[1];
        result.pause |= start && !previous[2];
        result.up |= up && !previous[3];
        result.down |= down && !previous[4];
        result.jumpHeld |= south;
        if (!result.vertical) result.vertical = float(down) - float(up);
        if (!result.move) {
            analog = std::abs(x) >= (analog ? 0.18f : 0.25f);
            result.move = dpad ? dpad : analog ? std::copysign((std::abs(x) - 0.18f) / 0.82f, x) : 0;
        }
        previous = {south, east, start, up, down};
        return result;
    }
};

#endif

#ifdef BARRELWING_SDL2
#include "../tekko/font.hpp"
#endif
class Game {
    enum class Screen { title, profiles, delivery, restart, play, pause, results, defeat, classes, code, ready, race, rest, report, setup, fight, breakTime, verdict, records, settings };
    SDL_Renderer* renderer;
#ifdef BARRELWING_SDL2
    PixelFont font{renderer};
    // Composite on a pixel grid before scaling once to the panel. Fractional
    // per-tile scaling can leave a row or column exposed on GLES and software.
    std::unique_ptr<SDL_Texture,decltype(&SDL_DestroyTexture)> canvas{nullptr,SDL_DestroyTexture};
#endif
    Art art;
    Audio audio;
    Journal journal;
    Controls controls;
    std::optional<Campaign> campaign;
    Screen screen = Screen::title;
    int choice = 0;
    bool recovering = false, exiting = false;
    int recoveryChoice = 0;
    int resultDelay = 0;
    int noticeTicks = 0;
    std::string_view notice;
    SDL_Color noticeColor = cyan;
#ifdef BARRELWING_SDL2
    std::optional<Courier> previous;
#endif

#include "sprint_ui.inc"
#include "menu_ui.inc"
#include "brawl_ui.inc"

    bool finish(bool quit) {
        if (screen == Screen::play) pause();
        // Pause already queued this snapshot. Only retry failed writes here.
        else if (journal.failed()) journal.enqueue();
        exiting = quit;
        recovering = !journal.flush();
        recoveryChoice = 0;
        if (recovering) return true;
        if (quit) return false;
        modeMenu();
        return true;
    }

    Profile& profile() { return journal.save.profiles[journal.save.selected]; }
    void open(Screen target, int focus = 0) {
#ifdef BARRELWING_SDL2
        previous.reset();
#endif
        screen = target;
        choice = focus;
        resultDelay = (target == Screen::results || target == Screen::defeat || target==Screen::report || target==Screen::verdict) ? 24 : 0;
    }
    int unlocked() {
        if(!profile().bridgeUnlocked) return 1;
        return profile().best(2)>0 ? 3 : 2;
    }
    int stageIndex(int id) const {
        for(int i=0;i<int(std::size(content::stages));++i)
            if(content::stages[i].id==id) return i;
        throw std::runtime_error("Missing native stage");
    }
    bool hasNext() const {
        return screen==Screen::results && stageIndex(campaign->stage.id)+1<int(std::size(content::stages));
    }
    void select(Buttons k, int count) { choice = (choice + int(k.down) - int(k.up) + count) % count; }
    void begin(const Snapshot& saved) { noticeTicks=0; campaign.emplace(saved); persist(); audio.track("forest"); open(Screen::play); }
    void pause() { persist(); open(Screen::pause); }
    void persist() {
        if (campaign->status != Campaign::Status::playing) return;
        profile().run = campaign->progress;
        journal.enqueue();
        campaign->acknowledgeSave();
    }

    void text(std::string_view label, float x, float y, SDL_Color color = cream, float scale = 1, bool center = false) {
        if (center) x -= float(label.size()) * 4 * scale;
#ifdef BARRELWING_SDL2
        font.draw(label,x,y,color,scale);
#else
        SDL_SetRenderScale(renderer, scale, scale);
        SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
        SDL_RenderDebugText(renderer, std::floor(x / scale), std::floor(y / scale), std::string(label).c_str());
        SDL_SetRenderScale(renderer, 1, 1);
#endif
    }
    void panel(float x, float y, float w, float h) {
        const SDL_FRect box{x, y, w, h};
        SDL_SetRenderDrawColor(renderer, 20, 26, 46, 245);
#ifdef BARRELWING_SDL2
        SDL_RenderFillRectF(renderer, &box);
        SDL_SetRenderDrawColor(renderer, 240, 192, 96, 255);
        SDL_RenderDrawRectF(renderer, &box);
#else
        SDL_RenderFillRect(renderer, &box);
        SDL_SetRenderDrawColor(renderer, 240, 192, 96, 255);
        SDL_RenderRect(renderer, &box);
#endif
    }
    void menu(int y, std::initializer_list<std::string> lines) {
        int index = 0;
        for (const auto& line : lines) {
            if(index==choice) fill(70,y-5,340,26,{49,65,90,255});
            text(index == choice ? ">" : " ", 77, float(y), gold, 2);
            text(line, 101, float(y), index == choice ? gold : cream, 2);
            ++index;
            y += 31;
        }
    }
    std::string profileLabel(int index) const {
        const auto& p = journal.save.profiles[index];
        if(mode==3) return std::to_string(index+1)+"  "+std::to_string(p.wins)+" W  "+std::to_string(p.losses)+" L";
        if(mode==1) return std::to_string(index+1)+"  CLASSIC "+std::to_string(p.sprintBest[0]);
        if(mode==2) return std::to_string(index+1)+"  COURSES "+std::to_string(p.family.size());
        return std::to_string(index + 1) + (p.run ? " DELIVERY SAVED" : p.best(3) ? " DRIFT CLEARED" : p.best(2) ? " BRIDGE CLEARED" : p.bestScore ? " TRAIL CLEARED" : " NEW COURIER");
    }
    void fill(float x,float y,float w,float h,SDL_Color c) {
        SDL_SetRenderDrawColor(renderer,c.r,c.g,c.b,c.a);
        const SDL_FRect rect{std::round(x),std::round(y),w,h};
#ifdef BARRELWING_SDL2
        SDL_RenderFillRectF(renderer,&rect);
#else
        SDL_RenderFillRect(renderer,&rect);
#endif
    }
    void windScene(float camera,float top) {
        for(const auto& z:content::channels) {
            if(z.right<camera || z.left>camera+width) continue;
            const float left=z.left-camera;
            fill(left,z.top-top,z.right-z.left,z.bottom-z.top,{21,47,92,106});
            for(int j=0;j<8;++j) {
                const float x=left+std::fmod(j*79.f+campaign->progress.ticks*.8f,z.right-z.left-24);
                const float y=z.top-top+10+std::fmod(j*39.f,z.bottom-z.top-20);
                for(int k=-2;k<=2;++k) fill(x-std::abs(k)*2,y+k*2,3,2,{188,251,255,145});
            }
            for(const auto& g:z.gates) {
                const auto gap=g.opening(z.top,z.bottom,campaign->progress.ticks);
                const float x=gap.x-camera;
                if(x< -16 || x>width+16) continue;
                for(bool upper:{true,false}) {
                    const float y=(upper?z.top:gap.bottom)-top;
                    const float h=upper?gap.top-z.top:z.bottom-gap.bottom;
                    fill(x-11,y,22,h,{29,40,61,255});
                    fill(x-9,y,18,h,{83,60,55,255});
                    fill(x-6,y,4,h,{173,103,56,255});
                    fill(x+5,y,2,h,{127,79,53,255});
                    for(float r=9;r<h-8;r+=20) fill(x-9,y+r,18,2,{56,44,44,255});
                    const float edge=upper?y+h-6:y;
                    fill(x-13,edge,26,6,{23,31,47,255});
                    fill(x-11,edge+1,22,4,g.amplitude?gold:cyan);
                }
                const float center=(gap.top+gap.bottom)/2-top;
                for(int i=0;i<=4;++i) {
                    fill(x+i*2-4,center-8+i*2,4,2,cream);
                    fill(x+i*2-4,center+8-i*2,4,2,cream);
                }
            }
        }
        for(const auto& spark:campaign->sparks) {
            fill(spark.x-camera-5,spark.y-top-5,10,10,{177,41,86,255});
            fill(spark.x-camera-3,spark.y-top-3,6,6,cream);
        }
    }
    void drawStage(float camera, float top, const Courier& p) {
        if(campaign->stage.id==3) windScene(camera,top);
        // Keep scenery behind the walkable outline, pickups and ladder rails.
        art.tint("tree",{140,174,174,112});
        for (const auto& e : campaign->entities) {
            if (e.object.kind==ObjectKind::decor && e.x>=camera-120 && e.x<=camera+width+120)
                art.sprite(e.object.name,e.x-camera,e.y-top);
        }
        for (const auto& block : campaign->stage.terrain) {
            if (block.x + block.w < camera || block.x > camera + width) continue;
            const float x = block.x - camera, y = block.y - top;
            if (block.plank) art.draw("plank", x, y, block.w, 12);
            else {
                art.tile("forest_fill", x, y, block.w, block.h);
                art.tile("forest_top", x, y, block.w, float(campaign->stage.tile));
            }
        }
        for (const auto& entity : campaign->entities) {
            if (entity.object.kind != ObjectKind::ladder) continue;
            const float x=entity.x-camera, y=entity.y-top, length=entity.object.parameter;
            if(x < -16 || x > width+16 || y>height || y+length<0) continue;
            // The vine sprite is a curved garland. Give the climbable span continuous rails.
            for(int side : {-1,1}) {
                fill(x+side*8-2,y,5,length,{48,33,30,255});
                fill(x+side*8-1,y,2,length,gold);
            }
            for(float rung=4; rung<length; rung+=9) {
                fill(x-8,y+rung,17,4,{52,29,33,255});
                fill(x-7,y+rung,15,2,cream);
            }
            art.draw("vine",x-17,y-4,34,21);
        }
        for (const auto& entity : campaign->entities) {
            if (entity.removed || entity.x < camera - 120 || entity.x > camera + width + 120) continue;
            const auto& spec = entity.object;
            const float x = entity.x - camera, y = entity.y - top;
            switch (spec.kind) {
            case ObjectKind::decor: break;
            case ObjectKind::enemy:
                if(spec.name=="wisp") {
                    art.draw(spec.name,x-20,y-40,40,40,campaign->progress.ticks/8);
                    if(entity.timer>0) { fill(x-8,y-52,16,13,{133,37,65,255}); text("!",x-4,y-50,cream); }
                } else art.sprite(spec.name, x, y, campaign->progress.ticks / (spec.name=="bird"?5:7));
                break;
            case ObjectKind::flight: break;
            case ObjectKind::windCrystal:
                fill(x-11,y-1,22,2,cyan);
                fill(x-1,y-11,2,22,cyan);
                art.draw("gem_red",x-9,y-9,18,18);
                break;
            case ObjectKind::coin: art.draw("acorn", x - 10, y - 10, 20, 20, campaign->progress.ticks / 6); break;
            case ObjectKind::gem: art.draw("gem_blue", x - 9, y - 9, 18, 18); break;
            case ObjectKind::powerup: art.draw(spec.alternate, x - 10, y - 10, 20, 20); break;
            case ObjectKind::checkpoint: art.sprite(campaign->progress.checkpoint == spec.id ? "flag_b" : "flag_a", x, y); break;
            case ObjectKind::spring: art.sprite("spring", x, y); break;
            case ObjectKind::exit: art.sprite("door", x, y); break;
            case ObjectKind::fallingPlatform:
                art.draw("plank", x - spec.parameter / 2 + (entity.timer % 2), y, spec.parameter, 12);
                if (entity.timer) {
                    SDL_SetRenderDrawColor(renderer, gold.r, gold.g, gold.b, 255);
#ifdef BARRELWING_SDL2
                    SDL_RenderDrawLineF(renderer,x-10,y,x-7,y+8);
                    SDL_RenderDrawLineF(renderer,x+5,y,x+8,y+7);
#else
                    SDL_RenderLine(renderer, x - 10, y, x - 7, y + 8);
                    SDL_RenderLine(renderer, x + 5, y, x + 8, y + 7);
#endif
                }
                break;
            case ObjectKind::barrelSpawner:
                // A fixed launcher must look different from a live barrel.
                fill(x-10,y-6,20,6,{49,32,35,255});
                fill(x-9,y-6,18,2,gold);
                if (entity.timer<=45) {
                    fill(x-11,y-24,22,16,{95,26,42,255});
                    text(spec.secondary>0 ? "!>" : "<!",x-8,y-20,cream);
                    fill(x-10,y-10,20*(46-entity.timer)/45.f,2,gold);
                }
                break;
            case ObjectKind::ladder: break;
            case ObjectKind::tutorial: break;
            }
        }
        for (const auto& barrel : campaign->barrels) {
            if (barrel.y-top < -10 || barrel.y-top > height+10 || barrel.x-camera < -10 || barrel.x-camera > width+10) continue;
            if (barrel.variant=="bouncing") {
                fill(barrel.x-camera-5,barrel.y-top-13,10,2,gold);
                fill(barrel.x-camera-2,barrel.y-top-15,4,2,gold);
            }
            art.draw(barrel.variant == "fast" ? "barrel_fast" : "barrel", barrel.x - camera - 9, barrel.y - top - 9, 18, 18);
        }
        const auto anim = campaign->protectedNow() && campaign->progress.ticks % 12 < 4 ? content::pip_hurt
            : campaign->isClimbing() ? content::pip_climb
            : !p.grounded ? content::pip_jump : std::abs(p.vx) > 8 ? content::pip_run : content::pip_idle;
        const auto frame = anim.first + (campaign->progress.ticks * anim.rate / 60) % (anim.last - anim.first + 1);
        if(campaign->dashing()) {
            for(int j=1;j<=3;++j)
                fill(p.x-camera-p.facing*(14+j*6)-5,p.y-top-6-j*5,12,2,cyan);
        }
        art.draw("pip", p.x - camera - 28, p.y - top - 35, 57, 45, int(frame), p.facing < 0);
    }
    std::string gemCount() const {
        int total=0, found=0;
        for (const auto& e: campaign->entities) if (e.object.kind==ObjectKind::gem) {
            ++total;
            found+=e.removed;
        }
        return "GEMS "+std::to_string(found)+"/"+std::to_string(total);
    }
    void route() {
        const auto& p=campaign->courier;
        const Object* goal=nullptr;
        const Object* rung=nullptr;
        int total=0, below=0;
        for (const auto& o:campaign->stage.objects) {
            if(o.kind==ObjectKind::exit) goal=&o;
            if(o.kind!=ObjectKind::ladder) continue;
            ++total;
            if(o.y>=p.y-1) ++below;
            else if(!rung || o.y>rung->y) rung=&o;
        }
        text(gemCount(),16,33,cyan);
        if(campaign->waitingAtGate()) text("A RISE / WAIT TO DIP",110,33,gold);
        else if (noticeTicks) text(notice,110,33,noticeColor);
        else if(campaign->channel()) text("FLAP INTO THE GAPS",110,33,cyan);
        else if(campaign->stage.id==3 && p.x<content::channels[1].left) text("RIDE THE WIND  >",110,33,gold);
        else if (rung) {
            const auto direction=std::abs(p.x-rung->x)<=11 ? "UP" : p.x<rung->x ? "RIGHT" : "LEFT";
            text("LADDER "+std::to_string(below+1)+"/"+std::to_string(total)+"   "+direction,110,33,gold);
        } else if (goal) text(goal->x>=p.x ? "DOOR TO THE RIGHT" : "DOOR TO THE LEFT",110,33,gold);
        if (goal && (total ? goal->y!=campaign->stage.spawnY : goal->x!=campaign->stage.spawnX)) {
            const float fraction=total ? (campaign->stage.spawnY-p.y)/(campaign->stage.spawnY-goal->y)
                                       : (p.x-campaign->stage.spawnX)/(goal->x-campaign->stage.spawnX);
            fill(278,34,178,5,{62,74,96,255});
            fill(278,34,178*std::clamp(fraction,0.f,1.f),5,cyan);
            fill(455,31,3,11,gold);
        }
    }
    void hud() {
        panel(7,7,466,40);
        route();

        for (int i = 0; i < 3; ++i) art.draw(i < campaign->progress.hearts ? "ui_heart" : "ui_heart_empty", 16 + i * 22, 17, 18, 15);
        if (campaign->hasShield()) art.draw("power_shield", 84, 16, 16, 16);
        text("LIVES " + std::to_string(campaign->progress.lives), 110, 18);
        text("ACORNS " + std::to_string(campaign->progress.coins), 182, 18, gold);
        text(campaign->channel() ? "FLIGHT" : "FLAPS " + std::to_string(campaign->courier.flaps), 278, 18, cyan);
        text(campaign->dashReady() ? "DASH READY" : "RECHARGING", 359, 18);
        int left=16;
        auto badge=[&](std::string_view icon,int remaining) {
            if(remaining<=0) return;
            panel(float(left),51,54,20);
            art.draw(icon,float(left+3),54,14,14);
            text(std::to_string((remaining+59)/60)+"s",float(left+21),57,gold);
            left+=58;
        };
        badge("ui_paw",campaign->priorityTicks());
        badge("power_triple",campaign->tripleTicks());
        badge("power_magnet",campaign->magnetTicks());
        badge("power_swift",campaign->swiftTicks());
        if(campaign->comboStreak()>1) {
            panel(402,51,65,20);
            text("RUN X"+std::to_string(campaign->comboStreak()),409,57,gold);
        }
        auto hint = campaign->hint(controls.connected());
#ifdef BARRELWING_SDL2
        hint = campaign->hint(true);
        if (hint.starts_with("PUSH THE STICK RIGHT")) hint="RIGHT TO RUN   A JUMP   B DASH   START PAUSE";
        else if (hint.starts_with("PUSH THE STICK UP")) hint="UP / DOWN TO CLIMB   A TO JUMP OFF";
        else if (hint.starts_with("RELEASE JUMP")) hint="TAP A AGAIN IN THE AIR FOR A FLAP";
        else if (hint.starts_with("TAP DASH")) hint="B DASH THROUGH ENEMIES   LAND TO REFILL FLAPS";
#endif
        if (!hint.empty() && !campaign->channel()) {
            panel(8, 307, 464, 37);
            const auto split = hint.size() > 54 ? hint.rfind(' ', 54) : std::string_view::npos;
            text(hint.substr(0, split), 240, 315, gold, 1, true);
            if (split != std::string_view::npos) text(hint.substr(split + 1), 240, 329, gold, 1, true);
        }
    }
public:
    Game(SDL_Renderer* renderer, const Path& contentDir, const Path& saveDir)
        : renderer(renderer), art(renderer, contentDir), audio(contentDir), journal(saveDir) {
        audio.track("title");
#ifdef BARRELWING_SDL2
        if(SDL_RenderTargetSupported(renderer)) {
            canvas.reset(SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,width,height));
            if(canvas) SDL_SetTextureScaleMode(canvas.get(),SDL_ScaleModeNearest);
        }
        if(!canvas) SDL_Log("Rendering directly to display");
#endif
    }

    void handle(const SDL_Event& event) {
        const bool disconnected = controls.removed(event);
        controls.handle(event);
#ifdef BARRELWING_SDL2
        const bool lost = event.type==SDL_APP_WILLENTERBACKGROUND ||
            (event.type==SDL_WINDOWEVENT && event.window.event==SDL_WINDOWEVENT_FOCUS_LOST);
#else
        const bool lost = event.type == SDL_EVENT_WILL_ENTER_BACKGROUND || event.type == SDL_EVENT_WINDOW_FOCUS_LOST;
#endif
        if ((disconnected || lost) && screen == Screen::play) pause();
        if ((disconnected || lost) && screen == Screen::fight) open(Screen::breakTime);
        if ((disconnected || lost) && screen == Screen::race) open(Screen::rest);
    }
    bool step() {
        return advance(controls.take(screen == Screen::play || screen==Screen::fight));
    }
    void metrics(int frames,int hz) { fps=frames; refresh=hz; }
    const Brawl& activeBrawl() const { return bout.value(); }
    bool atTitle() const { return screen==Screen::title; }
    bool inCode() const { return screen==Screen::code; }
    const Sprint& activeSprint() const { return sprint.value(); }
    const Campaign& active() const { return campaign.value(); }
    bool advance(const Buttons& keys) {
        if (recovering) {
            recoveryChoice = (recoveryChoice + 3 + int(keys.down) - int(keys.up)) % 3;
            if (keys.back || (keys.confirm && recoveryChoice == 1)) recovering = false;
            else if (keys.confirm && recoveryChoice == 0) return finish(exiting);
            else if (keys.confirm) return false;
            return true;
        }
        if (keys.mute) audio.toggleMute();
        // Ignore repeated jumps and dashes on arrival. Direction alone must
        // never prevent a player from dismissing the result.
        if (resultDelay) {
            if (resultDelay > 1 || !(keys.confirm || keys.jumpHeld || keys.back || keys.pause))
                --resultDelay;
            audio.update();
            return true;
        }
        switch (screen) {
        case Screen::classes: case Screen::code: case Screen::ready:
        case Screen::race: case Screen::rest: case Screen::report:
            sprintStep(keys);
            break;
        case Screen::setup: case Screen::fight: case Screen::breakTime: case Screen::verdict:
            brawlStep(keys);
            break;
        case Screen::records:
            select(keys,3);
            if(horizontalStep(keys)) recordPage^=1;
            if(keys.back) open(Screen::title,4);
            break;
        case Screen::settings:
            select(keys,3);
            if(keys.back || (keys.confirm && choice==2)) open(Screen::title,5);
            else if(keys.confirm) {
                if(choice==0) journal.save.swapAttack=!journal.save.swapAttack;
                else journal.save.showFps=!journal.save.showFps;
                journal.enqueue();
            }
            break;
        case Screen::title:
            select(keys,std::size(modes));
            if (keys.back || (keys.confirm && choice==6)) return finish(true);
            if (keys.confirm) {
                previousAxis=recordPage=0;
                if(choice==4) open(Screen::records,journal.save.selected);
                else if(choice==5) open(Screen::settings);
                else { mode=choice; open(Screen::profiles, journal.save.selected); }
            }
            break;
        case Screen::profiles:
            select(keys, 3);
            if (keys.back) modeMenu();
            else if (keys.confirm) {
                if(journal.save.selected!=choice) { journal.save.selected=choice; journal.enqueue(); }
                invalidCode=false;
                previousAxis=cursor=0;
                if(mode==3) { exhibition=profile().setup; open(Screen::setup); break; }
                open(mode==0?Screen::delivery:mode==1?Screen::classes:Screen::code);
            }
            break;
        case Screen::delivery:
            select(keys, profile().run ? 3 : unlocked()+1);
            if (keys.back) open(Screen::profiles, journal.save.selected);
            else if (keys.confirm) {
                if (choice == 0) begin(profile().run.value_or(Snapshot{}));
                else if (choice == 1 && profile().run) open(Screen::restart);
                else if (!profile().run && choice<unlocked()) begin(Snapshot{.stageId = content::stages[choice].id});
                else open(Screen::profiles, journal.save.selected);
            }
            break;
        case Screen::restart:
            select(keys, 2);
            if (keys.back || (keys.confirm && choice == 0)) open(Screen::delivery);
            else if (keys.confirm) begin(Snapshot{.stageId = profile().run->stageId});
            break;
        case Screen::play: {
            const bool previousShield=campaign->hasShield();
            const bool flying=campaign->channel();
            const int previousSwift=campaign->swiftTicks();
            if (keys.pause || keys.back) { pause(); break; }
#ifdef BARRELWING_SDL2
            previous=campaign->courier;
#endif
            campaign->step({keys.move, keys.confirm, keys.jumpHeld, keys.dash, keys.vertical});
            if (noticeTicks>0) --noticeTicks;
            for (const auto cue : campaign->cues) {
                audio.play(cue);
                auto notify=[&](std::string_view message,SDL_Color tint) {
                    notice=message; noticeColor=tint; noticeTicks=54;
                };
                switch (cue) {
                case Campaign::Cue::magic:
                    if(campaign->channel()) notify(!flying ? "TAP A TO RISE" : campaign->swiftTicks()>previousSwift ? "SWIFT ON LANDING" : "WIND COVER",cyan);
                    break;
                case Campaign::Cue::checkpoint: notify("FLAG  HEARTS FULL",cyan); break;
                case Campaign::Cue::hurt: notify(previousShield ? "SHIELD BLOCK" : "OUCH  -1 HEART",{255,145,135,255}); break;
                case Campaign::Cue::defeat: notify("BACK IN ACTION",gold); break;
                case Campaign::Cue::life: notify("EXTRA LIFE",gold); break;
                case Campaign::Cue::gem: notify("GEM  +300",cyan); break;
                case Campaign::Cue::stomp: notify("SMASH!",gold); break;
                default: break;
                }
            }
            if (campaign->status == Campaign::Status::cleared) {
                profile().complete(campaign->stage.id,campaign->progress.score);
                profile().run.reset();
                journal.enqueue();
                open(Screen::results);
                audio.track("title");
            } else if (campaign->status == Campaign::Status::gameOver) {
                profile().run.reset();
                journal.enqueue();
                open(Screen::defeat);
            } else if (campaign->saveRequested()) persist();
            break;
        }
        case Screen::pause:
            select(keys, 3);
            if (keys.pause || keys.back || (keys.confirm && choice == 0)) open(Screen::play);
            else if (keys.confirm) return finish(choice == 2);
            break;
        case Screen::results:
        case Screen::defeat: {
            const bool next = hasNext();
            select(keys, next ? 3 : 2);
            if (keys.back || (keys.confirm && choice == (next ? 2 : 1))) {
                campaign.reset(); open(Screen::delivery); audio.track("title");
            } else if (keys.confirm) {
                if (next && choice == 0) begin(Snapshot{.stageId = content::stages[stageIndex(campaign->stage.id)+1].id});
                else if (screen == Screen::results) begin(Snapshot{.stageId = campaign->stage.id});
                else { campaign->continueDelivery(); persist(); open(Screen::play); }
            }
            break;
        }
        }
        audio.update();
        return true;
    }

    bool shutdown() { return !finish(true); }

    void draw([[maybe_unused]] float phase=1.f) {
        Courier shown=campaign ? campaign->courier : Courier{};
#ifdef BARRELWING_SDL2
        if(canvas && SDL_SetRenderTarget(renderer,canvas.get())!=0) canvas.reset();
        if (previous && phase<1.f) {
            shown.x=scrollSample(previous->x,shown.x,shown.vx,phase);
            if (campaign->isClimbing())
                shown.y=scrollSample(previous->y,shown.y,std::copysign(content::climbSpeed,shown.y-previous->y),phase);
        }
#endif
        SDL_SetRenderDrawColor(renderer, 8, 14, 24, 255);
        SDL_RenderClear(renderer);
        const float camera = sprint && (screen==Screen::race || screen==Screen::rest) ? float(sprint->distance/Sprint::unit) : campaign ? std::clamp(shown.x - width * 0.40f, 0.0f, std::max(0.0f, float(campaign->stage.width - width))) : 0;
        const float top = campaign && campaign->stage.id==3 ? -12 : campaign && campaign->stage.height > height
            ? std::clamp(shown.y - height * 0.64f, -30.0f, float(campaign->stage.height - height)) : -26;
        const bool bridge=campaign && campaign->stage.id==2;
        const float ascent=bridge ? std::clamp(1.f-top/float(campaign->stage.height-height),0.f,1.f) : 0.f;
        // Overlap the layers. Keep the opaque sky behind
        // transparent ridges so their lower seams never cut through the scene.
        auto layer=[&](std::string_view key,float speed,float y,SDL_Color tint) {
            art.tint(key,tint);
            for(int i=0; layerX(camera*speed,i)<width; ++i)
                art.draw(key,layerX(camera*speed,i),y,288,376);
        };
        layer("bg_forest_clouds",.06f,-16+16*ascent,bridge ?
            SDL_Color{255,Uint8(179+50*ascent),Uint8(138+66*ascent),255} : SDL_Color{255,255,255,255});
        layer("bg_forest_mountains",.14f,-51+48*ascent,{160,209,229,164});
        layer("bg_forest_trees",.38f,-58+58*ascent,bridge ?
            SDL_Color{143,140,133,255} : SDL_Color{130,155,157,255});
        // Extend the dark base of the treeline below its last row.
        fill(0,318+58*ascent,width,42,bridge ? SDL_Color{0,44,67,255} : SDL_Color{0,49,78,255});
        if (campaign) drawStage(camera, top, shown);
        switch (screen) {
        case Screen::classes: case Screen::code: case Screen::ready:
        case Screen::race: case Screen::rest: case Screen::report:
            drawSprint();
            break;
        case Screen::setup: case Screen::fight: case Screen::breakTime: case Screen::verdict:
            drawBrawl(); break;
        case Screen::records: drawRecords(); break;
        case Screen::settings: drawControls(); break;
        case Screen::title: drawTitle(); break;
        case Screen::profiles:
            panel(38, 37, 404, 286);
            text(modes[mode],240,60,gold,2,true);
            text("CHOOSE A SAVE PROFILE",240,97,cyan,1,true);
            menu(131, {profileLabel(0), profileLabel(1), profileLabel(2)});
            text(mode==0?saveSummary(choice):mode==1?"GALE BEST "+std::to_string(journal.save.profiles[choice].sprintBest[1]):
                mode==2?"BEST SCORE PER CODE":"ONLY FINISHED MATCHES COUNT",240,247,cyan,1,true);
            text("A SELECT    B MAIN MENU",240,287,gold,1,true);
            break;
        case Screen::delivery: {
            panel(58, 56, 364, 250);
            text("VERDANT CANOPY", 240, 80, cream, 2, true);
            const auto& stage = content::stages[profile().run ? stageIndex(profile().run->stageId) : choice<unlocked()?choice:0];
            text(stage.title, 240, 115, gold, 1, true);
            text(stage.intro, 240, 133, cream, 1, true);
            text(padLabels() ? "A JUMP / FLAP   B DASH   START PAUSE" : "SPACE JUMP / FLAP   J DASH   P PAUSE", 240, 272, cyan, 1, true);
            if (profile().run) menu(153, {"RESUME DELIVERY", "RESTART DELIVERY", "PROFILES"});
            else if (unlocked()==3) menu(153, {"ACORN TRAIL", "BARREL BRIDGE", "CLOUDVINE DRIFT", "PROFILES"});
            else if (profile().bridgeUnlocked) menu(153, {"ACORN TRAIL", "BARREL BRIDGE", "PROFILES"});
            else menu(153, {"START DELIVERY", "PROFILES"});
            break;
        }
        case Screen::restart:
            panel(53, 95, 374, 174);
            text("REPLACE CHECKPOINT?", 240, 116, cream, 2, true);
            menu(156, {"KEEP CHECKPOINT", "START OVER"});
            break;
        case Screen::play: hud(); break;
        case Screen::pause:
            panel(58, 70, 364, 221);
            text("PAUSED", 240, 94, cream, 2, true);
            menu(134, {"RESUME", "SAVE TO MAIN MENU", "SAVE AND EXIT"});
            text(saveSummary(journal.save.selected),240,250,cyan,1,true);
            text("RESUME LATER FROM FLAG OR START",240,269,cream,1,true);
            break;
        case Screen::results: case Screen::defeat: {
            panel(53, 51, 374, 244);
            const bool cleared = screen == Screen::results;
            text(cleared ? "DELIVERY COMPLETE" : "OUT OF LIVES", 240, 76, cream, 2, true);
            text("SCORE " + std::to_string(campaign->progress.score), 240, 115, gold, 2, true);
            text("ACORNS " + std::to_string(campaign->progress.coins)+"     "+gemCount(), 240, 144, cyan, 1, true);
            if (resultDelay) text(resultDelay == 1 ? "RELEASE BUTTONS" : "DELIVERY REPORT", 240, 199, cyan, 1, true);
            else if (hasNext()) menu(173, {"NEXT DELIVERY", "REPLAY", "RETURN"});
            else menu(173, {cleared ? "REPLAY" : "CONTINUE", "RETURN"});
            break;
        }
        }
        if(journal.save.showFps && fps>0) {
            fill(404,0,76,13,{12,22,42,255});
            text(std::to_string(fps)+" FPS",442,3,cyan,1,true);
        }
        if (recovering) {
            panel(30, 60, 420, 240);
            text("SAVE FAILED", 240, 90, gold, 2, true);
            const int original = choice;
            choice = recoveryChoice;
            menu(132, {"RETRY SAVE", "GO BACK", "EXIT WITHOUT SAVING"});
            choice = original;
        } else if (journal.failed()) text("SAVE UNAVAILABLE", 346, 347, gold);
        else if(journal.saving()) text("SAVING...",396,348,gold);
#ifdef BARRELWING_SDL2
        if(canvas) {
            check(SDL_SetRenderTarget(renderer,nullptr)==0,"Restore display");
            SDL_SetRenderDrawColor(renderer,0,0,0,255);
            SDL_RenderClear(renderer);
            check(SDL_RenderCopy(renderer,canvas.get(),nullptr,nullptr)==0,"Present frame");
        }
#endif
    }
};
}

#if !defined(BARRELWING_FRONTEND_TEST) && !defined(BARRELWING_SDL2)
int main(int argc, char** argv) {
    try {
        check(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD), "Initialize SDL");
        SDL_Window* window = nullptr;
        SDL_Renderer* renderer = nullptr;
        check(SDL_CreateWindowAndRenderer("Barrelwing: The Great Sky Heist", 640, 480, SDL_WINDOW_RESIZABLE, &window, &renderer), "Open window");
        SDL_SetRenderLogicalPresentation(renderer, width, height, SDL_LOGICAL_PRESENTATION_LETTERBOX);
        SDL_SetRenderVSync(renderer, 1);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        const auto pref = argc > 2 ? nullptr : SDL_GetPrefPath("Barrelwing", "Native");
        check(argc > 2 || pref, "Locate saves");
        const Path saves = argc > 2 ? Path(argv[2]) : Path(std::u8string_view(reinterpret_cast<const char8_t*>(pref)));
        SDL_free(pref);
        const char* base = SDL_GetBasePath();
        check(base, "Locate assets");
        const Path contentDir = argc > 1 ? Path(argv[1]) : Path(std::u8string_view(reinterpret_cast<const char8_t*>(base))) / "content";
        {
            Game game(renderer, contentDir, saves);
            constexpr Uint64 interval = 1'000'000'000 / 60;
            auto* display=SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
            const int hz=display?int(std::round(display->refresh_rate)):0;
            Uint64 next = SDL_GetTicksNS(), sample=next;
            int frames=0;
            game.metrics(0,hz);
            bool running = true;
            while (running) {
                SDL_Event event;
                while (SDL_PollEvent(&event)) {
                    if (event.type == SDL_EVENT_QUIT) { running = !game.shutdown(); break; }
                    game.handle(event);
                }
                const auto now = SDL_GetTicksNS();
                if (now > next + interval * 4) next = now;
                while (running && now >= next) {
                    running = game.step();
                    next += interval;
                }
                if(now-sample>=1000000000) {
                    game.metrics(int(std::round(frames*1e9/(now-sample))),hz);
                    frames=0; sample=now;
                }
                if (running) { ++frames; game.draw(); SDL_RenderPresent(renderer); }
                if (const auto after = SDL_GetTicksNS(); running && next > after) SDL_DelayNS(next - after);
            }

        }
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        SDL_Quit();
        return 1;
    }
}
#endif
