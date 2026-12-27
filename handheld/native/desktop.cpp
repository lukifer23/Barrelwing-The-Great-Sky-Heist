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
#include "journal.hpp"
#include "navigation.hpp"
#include "sprint.hpp"

#include <algorithm>
#include <bit>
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

// Scroll past the edge of the frame without submitting invisible geometry.
// Also catch bad coordinates (e.g. an unsigned offset wrapping around) in
// the offscreen tour, before SDL rounds floats to native pixel positions.
bool visible(const SDL_FRect& box) {
#ifdef BARRELWING_FRONTEND_TEST
    if (!(std::abs(box.x) < 32768 && std::abs(box.y) < 32768 &&
          box.w >= 0 && box.w < 32768 && box.h >= 0 && box.h < 32768))
        throw std::runtime_error("Invalid draw bounds at " + std::to_string(box.x) + ", " + std::to_string(box.y) +
                                 " size " + std::to_string(box.w) + " x " + std::to_string(box.h));
#endif
    return box.w > 0 && box.h > 0 && box.x < width && box.y < height && box.x + box.w > 0 && box.y + box.h > 0;
}

class Art {
    using Texture = std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)>;
    struct Image { Texture texture; float w, h; int frames; };
    SDL_Renderer* renderer;
    std::unordered_map<std::string_view, Image> images;
#ifdef BARRELWING_SDL2
    // A software blitter pays to scale and modulate a whole sky every
    // frame. Cache one tile per parallax layer, never a whole level.
    struct SkyTile {
        Texture tile{nullptr,SDL_DestroyTexture};
        std::string_view key;
        int w = 0, h = 0;
        SDL_Color color{};
    };
    std::array<SkyTile,4> skyTiles;
    bool cacheSky = false;
#endif
public:
    Art(SDL_Renderer* renderer, const Path& directory) : renderer(renderer) {
#ifdef BARRELWING_SDL2
        SDL_RendererInfo info{};
        cacheSky = SDL_GetRendererInfo(renderer,&info)==0 && (info.flags & SDL_RENDERER_SOFTWARE) &&
            SDL_RenderTargetSupported(renderer);
#endif
        images.reserve(std::size(content::textures));
        for (const auto& spec : content::textures) {
#ifdef BARRELWING_SDL2
            (void)directory;
            // The ARM asset bank already lives in memory. Upload from it
            // directly instead of allocating two more copies of each sheet.
            const auto file = resource(std::string(spec.key)+".rgba");
            if (file.size() < 8) throw std::runtime_error("Missing texture header");
            const auto* header = reinterpret_cast<const unsigned char*>(file.data());
#else
            std::ifstream file(directory / (std::string(spec.key) + ".rgba"), std::ios::binary);
            std::array<unsigned char, 8> header{};
            if (!file.read(reinterpret_cast<char*>(header.data()), header.size()))
                throw std::runtime_error("Missing texture header");
#endif
            auto dimension = [&](int at) {
                return unsigned(header[at]) | (unsigned(header[at + 1]) << 8) | (unsigned(header[at + 2]) << 16) | (unsigned(header[at + 3]) << 24);
            };
            const auto w = dimension(0), h = dimension(4);
            if (!w || !h || w > 4096 || h > 4096 || w < unsigned(spec.frameWidth*spec.frames) || h < unsigned(spec.frameHeight))
                throw std::runtime_error(std::string("Unreadable image ") + spec.key);
#ifdef BARRELWING_SDL2
            const auto pixels = file.substr(8);
            if (pixels.size() != w*h*4) throw std::runtime_error(std::string("Truncated image ") + spec.key);
#else
            std::vector<char> pixels(w * h * 4);
            if (!file.read(pixels.data(), pixels.size())) throw std::runtime_error(std::string("Truncated image ") + spec.key);
#endif
            Texture uploaded(SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h), SDL_DestroyTexture);
            auto* texture = uploaded.get();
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
            images.emplace(spec.key, Image{std::move(uploaded), float(spec.frameWidth), float(spec.frameHeight), spec.frames});
        }
    }

    void tint(std::string_view key, SDL_Color color) {
        auto* texture = images.at(key).texture.get();
        SDL_SetTextureColorMod(texture,color.r,color.g,color.b);
        SDL_SetTextureAlphaMod(texture,color.a);
    }
#ifdef BARRELWING_SDL2
    void invalidateSky() {
        for (auto& entry : skyTiles) entry.key={};
    }
    SDL_Texture* skyTile(size_t index, std::string_view key, SDL_Color color, int w, int h) {
        if (!cacheSky || index >= skyTiles.size()) return nullptr;
        auto& entry = skyTiles[index];
        auto& t = entry.tile;
        if (!t || entry.w!=w || entry.h!=h) {
            t.reset(SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_TARGET,w,h));
            if (!t) { cacheSky = false; return nullptr; }
            SDL_SetTextureBlendMode(t.get(),SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(t.get(),SDL_ScaleModeNearest);
            entry.w=w;
            entry.h=h;
            entry.key={};
        }
        const auto c = entry.color;
        if (entry.key==key && c.r==color.r && c.g==color.g && c.b==color.b && c.a==color.a) return t.get();

        auto* target = SDL_GetRenderTarget(renderer);
        auto* source = images.at(key).texture.get();
        if (SDL_SetRenderTarget(renderer,t.get())!=0) { cacheSky=false; return nullptr; }
        // Copy straight alpha so transparent parts still reveal lower layers.
        SDL_SetTextureBlendMode(source,SDL_BLENDMODE_NONE);
        const bool ok = SDL_RenderCopy(renderer,source,nullptr,nullptr)==0;
        SDL_SetTextureBlendMode(source,SDL_BLENDMODE_BLEND);
        check(SDL_SetRenderTarget(renderer,target)==0,"Restore backdrop");
        if (!ok) { cacheSky=false; return nullptr; }
        entry.key=key;
        entry.color=color;
        return t.get();
    }
#endif
    void draw(std::string_view key, float x, float y, float w, float h, int frame = 0, bool flip = false) const {
        const SDL_FRect destination{std::round(x), std::round(y), w, h};
        if (!visible(destination)) return;
        const auto& image = images.at(key);
        const SDL_FRect source{float(frame % image.frames) * image.w, 0, image.w, image.h};
#ifdef BARRELWING_SDL2
        const SDL_Rect crop{int(source.x),0,int(source.w),int(source.h)};
        if (flip) SDL_RenderCopyExF(renderer,image.texture.get(),&crop,&destination,0,nullptr,SDL_FLIP_HORIZONTAL);
        else SDL_RenderCopyF(renderer,image.texture.get(),&crop,&destination);
#else
        SDL_RenderTextureRotated(renderer, image.texture.get(), &source, &destination, 0, nullptr, flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
#endif
    }
    void sprite(std::string_view key, float x, float bottom, int frame = 0, bool flip = false, float scale = 1) const {
        const auto& image = images.at(key);
        draw(key, x - image.w * scale / 2, bottom - image.h * scale, image.w * scale, image.h * scale, frame, flip);
    }
    void tile(std::string_view key, float x, float y, float w, float h) const {
        const SDL_FRect destination{std::round(x), std::round(y), w, h};
        if (!visible(destination)) return;
#ifdef BARRELWING_SDL2
        const auto& image = images.at(key);
        for (int j=0; j<h && destination.y+j<height; j+=int(image.h)) {
            if (destination.y+j+image.h<=0) continue;
            for (int i=0; i<w && destination.x+i<width; i+=int(image.w)) {
                if (destination.x+i+image.w<=0) continue;
                SDL_Rect crop{0,0,int(std::min(image.w,w-i)),int(std::min(image.h,h-j))};
                SDL_FRect dst{destination.x+i,destination.y+j,float(crop.w),float(crop.h)};
                SDL_RenderCopyF(renderer,image.texture.get(),&crop,&dst);
            }
        }
#else
        SDL_RenderTextureTiled(renderer, images.at(key).texture.get(), nullptr, 1, &destination);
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
    enum class Screen { title, profiles, map, delivery, restart, play, pause, results, defeat, ending,
                        classes, code, ready, race, rest, report, setup, fight, breakTime, verdict, records, settings };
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
    bool waitingForMove = false;
    int noticeTicks = 0;
    std::string_view notice;
    SDL_Color noticeColor = cyan;
#ifdef BARRELWING_SDL2
    std::optional<Courier> previous;
    bool background = false, unfocused = false;
#endif

#include "sprint_ui.inc"
#include "menu_ui.inc"
#include "brawl_ui.inc"
#include "route_book.inc"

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
        resultDelay = target == Screen::ending ? 60 :
            (target == Screen::results || target == Screen::defeat || target==Screen::report || target==Screen::verdict) ? 24 : 0;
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
    void begin(const Snapshot& saved) {
        noticeTicks = 0;
        flashes = {};
        launchTick = saved.ticks;
        hurtFrames = 0;
        campaign.emplace(saved);
        waitingForMove = true;
        followCourier(true);
        persist();
        audio.track(campaign->stage.theme);
        open(Screen::play);
    }
    void pause() { persist(); open(Screen::pause); }
    void persist() {
        if (campaign->status != Campaign::Status::playing) return;
        profile().run = campaign->progress;
        journal.enqueue();
        campaign->acknowledgeSave();
    }

#ifdef BARRELWING_FRONTEND_TEST
    std::vector<SDL_FRect> labels;
#endif
    void text(std::string_view label, float x, float y, SDL_Color color = cream, float scale = 1, bool center = false) {
        if (center) x -= float(label.size()) * 4 * scale;
#ifdef BARRELWING_FRONTEND_TEST
        // Signs, arrows and warnings in the scrolling world can clip.
        // The HUD, menus and longer instructions must stay readable.
        if (label.size()>3) {
            const SDL_FRect box{x,y,float(label.size())*8*scale,8*scale};
            if (x<0 || y<0 || x+box.w>width || y+box.h>height)
                throw std::runtime_error("Text outside viewport: "+std::string(label));
            for (const auto& other : labels) {
                if (x+box.w>other.x && y+box.h>other.y && x<other.x+other.w && y<other.y+other.h)
                    throw std::runtime_error("Text overlaps another label: "+std::string(label));
            }
            labels.push_back(box);
        }
#endif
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
    void menu(int y, std::initializer_list<std::string> lines, int selected = -1) {
        const int focus = selected < 0 ? choice : selected;
        int index = 0;
        for (const auto& line : lines) {
            if(index==focus) fill(70,y-5,340,26,{49,65,90,255});
            text(index == focus ? ">" : " ", 77, float(y), gold, 2);
            text(line, 101, float(y), index == focus ? gold : cream, 2);
            ++index;
            y += 31;
        }
    }
    std::string profileLabel(int index) const {
        const auto& p = journal.save.profiles[index];
        if(mode==3) return std::to_string(index+1)+"  "+std::to_string(p.wins)+" W  "+std::to_string(p.losses)+" L";
        if(mode==1) return std::to_string(index+1)+"  CLASSIC "+std::to_string(p.sprintBest[0]);
        if(mode==2) return std::to_string(index+1)+"  COURSES "+std::to_string(p.family.size());
        const int complete = p.cleared();
        if (!p.run && !complete) return std::to_string(index + 1) + "  NEW COURIER";
        return std::to_string(index + 1) + "  " + std::to_string(complete) + "/" + std::to_string(stageCount) +
            (p.run ? " SAVED" : complete == stageCount ? " DONE!" : " CLEAR");
    }
    void fill(float x,float y,float w,float h,SDL_Color c) {
        const SDL_FRect rect{std::round(x),std::round(y),w,h};
        if (!visible(rect)) return;
        SDL_SetRenderDrawColor(renderer,c.r,c.g,c.b,c.a);
#ifdef BARRELWING_SDL2
        SDL_RenderFillRectF(renderer,&rect);
#else
        SDL_RenderFillRect(renderer,&rect);
#endif
    }
#include "backdrop.inc"
#include "stage_art.inc"
    void windScene(float camera,float top) {
        for(const auto& z:campaign->stage.channels) {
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
    }
    void drawStage(float camera, float top, const Courier& p) {
        const auto& stage = campaign->stage;
        const bool metal = stage.theme == "factory";
        const bool storm = stage.theme == "storm";
        const auto tick = campaign->progress.ticks;
        const auto& sky = content::chapters[stage.chapter-1];
        const auto ambient = rgb(sky.tint);
        const auto rim = SDL_Color{Uint8((255+ambient.r)/2),Uint8((255+ambient.g)/2),Uint8((255+ambient.b)/2),255};
        for (auto key : {"forest_fill", "factory_fill", "storm_fill"}) art.tint(key,ambient);
        for (auto key : {"forest_top", "factory_top", "storm_top"}) art.tint(key,rim);
        windScene(camera,top);
        // Keep scenery behind the walkable outline, pickups and ladder rails.
        art.tint("tree", {180,210,196,165});
        art.tint("bg_clouds", {234,211,255,121});
        art.tint("crate", {180,174,187,210});
        for (const auto& e : campaign->entities) {
            if (e.object.kind == ObjectKind::decor && e.x >= camera-240 && e.x <= camera+width+240)
                art.sprite(e.object.alternate, e.x-camera, e.y-top, 0, false, e.object.parameter);
        }
        for (const auto& block : campaign->stage.terrain) {
            if (block.x + block.w < camera || block.x > camera + width) continue;
            const float x = block.x - camera, y = block.y - top;
            if (y > height || y + block.h < 0) continue;
            if (block.plank) art.tile("plank", x, y, block.w, 12);
            else {
                const bool bolts = metal || block.metal;
                const float depth = block.y+block.h == stage.height ? std::max(block.h, height-y) : block.h;
                art.tile(bolts ? "factory_fill" : storm ? "storm_fill" : "forest_fill", x, y, block.w, depth);
                art.tile(bolts ? "factory_top" : storm ? "storm_top" : "forest_top", x, y, block.w, std::min(block.h, bolts ? 18.f : 32.f));
                groundShade(block,x,y,depth,sky.weather=="snow" && !bolts);
            }
        }
        // Other modes share the art bank and have their own lighting.
        for (auto key : {"forest_fill","factory_fill","storm_fill","forest_top","factory_top","storm_top"})
            art.tint(key,{255,255,255,255});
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
            if (!metal) art.draw("vine",x-17,y-4,34,21);
        }
        for (const auto& entity : campaign->entities) {
            const auto& spec = entity.object;
            if (entity.removed && spec.kind != ObjectKind::lever) continue;
            const float x = entity.x - camera, y = entity.y - top;
            if (x < -220 || x > width + 220 || y > height + 130 || (y < -40 && spec.kind != ObjectKind::gate && spec.kind != ObjectKind::updraft)) continue;
            switch (spec.kind) {
            case ObjectKind::decor: break;
            case ObjectKind::enemy: drawEnemy(entity, x, y, top); break;
            case ObjectKind::gate: drawGate(entity, x, y); break;
            case ObjectKind::boss: break; // Draw the actor at its current position.
            case ObjectKind::lever:
                art.draw(entity.removed ? "switch_on" : "switch_off", x-12, y-24, 24, 24);
                if (!entity.removed) targetArrow(x, y-31, gold);
                break;
            case ObjectKind::letter: envelope(x, y-13+std::sin(.09f*tick)*2); break;
            case ObjectKind::mover:
                art.tile("factory_plate", x-spec.parameter/2, y, spec.parameter, 12);
                fill(x-spec.parameter/2, y, spec.parameter, 2, cyan);
                text(spec.name == "x" ? "< >" : "^ v", x, y+2, ink, 1, true);
                break;
            case ObjectKind::conveyor:
                art.tile(tick / 7 % 2 ? "conveyor_1" : "conveyor_0", x-spec.parameter/2, y, spec.parameter, 16);
                for (float at=16; at<spec.parameter-5; at+=27) {
                    fill(x+at-spec.parameter/2-6, y+3, 12, 11, ink);
                    text(spec.secondary>0 ? ">" : "<", x+at-spec.parameter/2, y+5, gold, 1, true);
                }
                break;
            case ObjectKind::steam: case ObjectKind::lightning: drawWeather(spec,x,y); break;
            case ObjectKind::updraft:
                fill(x, y, spec.parameter, spec.secondary, {95,225,230,45});
                for (int i=0; i<9; ++i) {
                    const float at = x + (i % 3 + .5f) * spec.parameter/3;
                    const float yy = y + spec.secondary - std::fmod(i * 31.f + tick * 1.35f, spec.secondary);
                    fill(at,yy,2,8,cyan);
                    fill(at-2,yy+2,6,2,cyan);
                    fill(at-4,yy+4,10,2,cyan);
                }
                break;
            case ObjectKind::spikes:
                art.tile("spikes", x-spec.parameter/2, y-16, spec.parameter, 16);
                fill(x-spec.parameter/2,y-1,spec.parameter,2,{255,106,94,255});
                break;
            case ObjectKind::flight: break;
            case ObjectKind::windCrystal:
                fill(x-11,y-1,22,2,cyan);
                fill(x-1,y-11,2,22,cyan);
                art.draw("gem_red",x-9,y-9,18,18);
                break;
            case ObjectKind::coin: art.draw("acorn", x - 10, y - 10, 20, 20, campaign->progress.ticks / 6); break;
            case ObjectKind::gem: art.draw("gem_blue", x - 9, y - 9, 18, 18); break;
            case ObjectKind::powerup:
                if (spec.name == "stormcoat") {
                    fill(x-10,y-10,20,20,{16,57,65,230});
                    art.tint(spec.alternate, {110,255,174,255});
                }
                art.draw(spec.alternate, x - 10, y - 10, 20, 20);
                if (spec.name == "stormcoat") {
                    art.tint(spec.alternate, {255,255,255,255});
                    fill(x-10,y+10,20,2,mint);
                }
                break;
            case ObjectKind::checkpoint:
                fill(x-3,y-34,4,34,ink);
                fill(x-2,y-34,2,34,cream);
                art.draw(campaign->progress.checkpoint == spec.id ? "flag_b" : "flag_a", x-3, y-35, 26, 25);
                if (campaign->progress.checkpoint == spec.id) fill(x-6,y-3,11,3,mint);
                break;
            case ObjectKind::spring: art.sprite(entity.timer ? "spring_out" : "spring", x, y); break;
            case ObjectKind::exit:
                drawRecipient(entity,x,y);
                art.sprite("door", x, y);
                if (campaign->exitReady()) targetArrow(x,y-49,mint);
                else {
                    fill(x-16,y-28,32,6,ink);
                    fill(x-15,y-27,30,4,gold);
                    fill(x-6,y-30,12,11,ink);
                    text(campaign->lettersLeft() ? std::to_string(campaign->lettersLeft()) : "!", x, y-28, gold, 1, true);
                }
                break;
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
            drawBarrel(barrel,barrel.x-camera,barrel.y-top);
        }
        landingShadow(camera,top,p);
        drawBaron(camera, top);
        for (const auto& spark : campaign->sparks) drawSpark(spark,camera,top);
        drawFlashes(camera,top);
        const auto anim = waitingForMove ? content::pip_idle : hurtFrames ? content::pip_hurt
            : !p.grounded || campaign->dashing() ? content::pip_jump : std::abs(p.vx) > 8 ? content::pip_run : content::pip_idle;
        const bool hover = campaign->waitingAtGate();
        const bool glide = campaign->channel() && !hover && !campaign->dashing() && !hurtFrames;
        const bool falling = !p.grounded && p.vy>45 && !campaign->dashing() && !hurtFrames;
        const auto clock = hurtFrames ? unsigned(12-hurtFrames) : anim.first==content::pip_jump.first ? tick-launchTick : tick;
        const int frame = glide || falling ? int(10 + tick/8%3) :
            anim.first + int((clock * anim.rate / 60) % (anim.last - anim.first + 1));
        if (campaign->hasShield() || campaign->coatTicks()) {
            art.tint("shield_aura",campaign->hasShield() ? SDL_Color{255,255,255,132} : SDL_Color{125,255,164,159});
            art.draw("shield_aura", p.x-camera-37,p.y-top-53,74,68,(tick/6)%8);
        }
        if(campaign->dashing()) {
            for(int j=1;j<=3;++j)
                fill(p.x-camera-p.facing*(14+j*6)-5,p.y-top-6-j*5,12,2,cyan);
        }
        if (glide) {
            fill(p.x-camera-31, p.y-top-14, 14, 1, cyan);
            fill(p.x-camera-39, p.y-top-9, 17, 1, cream);
        }
        const bool blink = !waitingForMove && !hurtFrames && campaign->protectedNow() && tick%12 < 3;
        const auto* ladder = campaign->currentLadder();
        const auto key = ladder ? "pip_ladder" : "pip";
        if (blink) art.tint(key,{255,255,255,179});
        if (ladder) {
            // Anchor the gripping paw to the actual rounded rung. Holding
            // still or climbing down follows the same frames in reverse.
            const int offset = int(std::round(ladder->y-top)) + 5 - int(std::round(p.y-top));
            art.draw(key,p.x-camera-20,p.y-top-31,40,40,(offset%18+18)%18);
        } else if (hover) {
            // Fold in the long gliding pose to keep the nose off the post.
            constexpr int poses[]{0,1,2,1};
            art.draw(key,p.x-camera-38,p.y-top-35,57,45,hurtFrames ? int(frame) : poses[tick/5%4]);
        } else {
            // Artwork frames have different amounts of transparent padding.
            // Anchor Pip's torso over his collision box and keep the widest
            // spin on the floor, including a dash facing left.
            struct Pivot { int x, base; };
            constexpr Pivot roll[]{{29,43},{32,37},{38,35},{36,45}};
            const bool rolling = frame >= 14 && frame <= 17;
            const bool stretched = frame >= 8 && frame <= 13;
            const bool flip = !glide && p.facing < 0;
            const auto anchor = rolling ? roll[frame-14] :
                hurtFrames ? Pivot{35,32} : Pivot{stretched ? 38 : 33,35};
            const int w = rolling ? 45 : 57, h = rolling ? 36 : 45;
            const int offset = (anchor.x*w+28)/57;
            art.draw(key,p.x-camera-(flip ? w-offset : offset),p.y-top-(anchor.base*h+22)/45,w,h,frame,flip);
        }
        if (blink) art.tint(key,{255,255,255,255});
        if (hover) gateArrow(p.x-camera-10,p.y-top);
    }
    void route() {
        const auto& s = campaign->stage;
        const auto& p = campaign->courier;
        const auto& b = campaign->baron;
        const auto& goal = *std::ranges::find(s.objects, ObjectKind::exit, &Object::kind);
        const bool post = s.route == Route::post;
        const bool back = post && !campaign->lettersLeft();
        const Entity* lever = nullptr;
        for (const auto& e : campaign->entities)
            if (e.object.kind == ObjectKind::lever && !e.removed && std::abs(e.x-p.x)<185) lever = &e;
        drawGems(26,37,campaign->gemMask());
        const auto direction = [&](float x) { return x > p.x ? "RIGHT" : "LEFT"; };
        if (b.active()) {
            const bool warning = b.state == Baron::State::warning || b.state == Baron::State::attack;
            const float at = b.x - std::clamp(p.x-width*.4f,0.f,float(s.width-width));
            const bool away = at < -26 || at > width+26;
            text(away ? (at<0 ? "<  BARON LEFT" : "BARON RIGHT  >") :
                 b.vulnerable() ? "GO! DASH OR STOMP" : !warning ? "BARON" :
                 b.attack == Baron::Attack::sweep ? "SWEEP! JUMP" :
                 b.attack == Baron::Attack::flame ? "FIRE! JUMP" : "SPARKS! DODGE", 95, 33, b.vulnerable() && !away ? mint : gold);
            for (int i = 0; i < b.maxHp; ++i)
                art.draw(i < b.maxHp - campaign->progress.bossHits ? "ui_heart_gold" : "ui_heart_empty", 436-i*21, 31, 15, 12);
            return;
        }
        if (waitingForMove) text(padLabels() ? "READY! MOVE OR TAP A" : "MOVE OR TAP SPACE",95,33,mint);
        else if (campaign->gateHint()==Campaign::GateHint::rise) text(padLabels()?"TAP A TO RISE":"TAP SPACE TO RISE",95,33,gold);
        else if (campaign->gateHint()==Campaign::GateHint::dip) text("WAIT TO DIP",95,33,gold);
        else if (noticeTicks) text(notice,95,33,noticeColor);
        else if (campaign->channel()) text("FLAP INTO THE GAPS",95,33,cyan);
        else if (s.route != Route::trail) {
            text(towerGuide(*campaign).label(*campaign),95,33,gold);
        } else if (lever) {
            const bool close = std::abs(p.x-lever->x)<30;
            const auto to = close && p.y>lever->y+18 ? "UP" : close && p.y<lever->y-24 ? "DOWN" : direction(lever->x);
            text(std::string("LANTERN ")+to,95,33,gold);
        }
        else if (std::abs(goal.x-p.x) < 420) text(std::string("DOOR  ") + direction(goal.x),95,33,gold);
        else text(s.title,95,33,cream);
        float fraction = 0;
        if (post) fraction = (3-campaign->lettersLeft())/4.f + (back ? .25f*p.y/goal.y : 0.f);
        else if (s.route == Route::trail) fraction = (p.x-s.spawnX)/(goal.x-s.spawnX);
        else fraction = (p.y-s.spawnY)/(goal.y-s.spawnY);
        fill(298,34,158,5,{62,74,96,255});
        fill(298,34,158*std::clamp(fraction,0.f,1.f),5,cyan);
        fill(455,31,3,11,gold);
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
        if (campaign->coatTicks()) {
            art.tint("power_shield", {110,255,174,255});
            badge("power_shield",campaign->coatTicks());
            art.tint("power_shield", {255,255,255,255});
        }
        if(campaign->comboStreak()>1) {
            panel(402,51,65,20);
            text("RUN X"+std::to_string(campaign->comboStreak()),409,57,gold);
        }
        auto hint = campaign->hint(padLabels());
        if (hint.empty() && campaign->progress.ticks < 144 && campaign->stage.chapter > 1) hint = campaign->stage.intro;
        if (!hint.empty() && !campaign->channel() && !campaign->baron.active()) {
            const int y = campaign->courier.y - viewTop > 295 ? 79 : 307;
            panel(8, y, 464, 37);
            caption(hint, y+(hint.size()>54 ? 8 : 14), gold, 54);
        }
    }
#ifdef BARRELWING_SDL2
    void createCanvas() {
        if(SDL_RenderTargetSupported(renderer)) {
            canvas.reset(SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,width,height));
            if(canvas) SDL_SetTextureScaleMode(canvas.get(),SDL_ScaleModeNearest);
        }
        if(!canvas) SDL_Log("Rendering directly to display");
    }
#endif
public:
    Game(SDL_Renderer* renderer, const Path& contentDir, const Path& saveDir)
        : renderer(renderer), art(renderer, contentDir), audio(contentDir), journal(saveDir) {
        audio.track("title");
#ifdef BARRELWING_SDL2
        createCanvas();
#endif
    }

    void handle(const SDL_Event& event) {
        const bool disconnected = controls.removed(event);
        controls.handle(event);
#ifdef BARRELWING_SDL2
        // Driver resets invalidate the backing pixels even when SDL's
        // texture handles survive. Rebuild from the embedded bank and
        // leave the running delivery, controller and journal intact.
        if (event.type==SDL_RENDER_DEVICE_RESET) {
            canvas.reset();
            art = Art(renderer, {});
            font = PixelFont(renderer);
            createCanvas();
        } else if (event.type==SDL_RENDER_TARGETS_RESET) art.invalidateSky();
        const bool suspended = background || unfocused;
        if (event.type==SDL_APP_WILLENTERBACKGROUND) background = true;
        if (event.type==SDL_APP_DIDENTERFOREGROUND) background = false;
        if (event.type==SDL_WINDOWEVENT && event.window.event==SDL_WINDOWEVENT_FOCUS_LOST) unfocused = true;
        if (event.type==SDL_WINDOWEVENT && event.window.event==SDL_WINDOWEVENT_FOCUS_GAINED) unfocused = false;
        const bool lost = background || unfocused;
        if (lost != suspended) audio.background(lost);
#else
        const bool lost = event.type == SDL_EVENT_WILL_ENTER_BACKGROUND || event.type == SDL_EVENT_WINDOW_FOCUS_LOST;
#endif
        if ((disconnected || lost) && screen == Screen::play) pause();
        if ((disconnected || lost) && screen == Screen::fight) open(Screen::breakTime);
        if ((disconnected || lost) && screen == Screen::race) open(Screen::rest);
    }
    bool step() {
#ifdef BARRELWING_SDL2
        if (background || unfocused) return true;
#endif
        return advance(controls.take(screen == Screen::play || screen==Screen::fight));
    }
    void metrics(int frames,int hz) { fps=frames; refresh=hz; }
    const Brawl& activeBrawl() const { return bout.value(); }
    bool atTitle() const { return screen==Screen::title; }
#ifdef BARRELWING_FRONTEND_TEST
    int routeSelection() const { return screen == Screen::map ? selectedStage : -1; }
    bool atEnding() const { return screen == Screen::ending; }
    bool atControls() const { return screen == Screen::play; }
    bool atRecovery() const { return recovering; }
#endif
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
        if (screen == Screen::ending || screen == Screen::results) ++finaleTick;
        // Ignore repeated jumps and dashes on arrival. Direction alone must
        // never prevent a player from dismissing the result.
        if (resultDelay) {
            if (resultDelay > 1 || !(keys.confirm || keys.jumpHeld || keys.back || keys.pause))
                --resultDelay;
            audio.update();
            return true;
        }
        const Screen origin = screen;
        const int oldChoice = choice;
        const int oldStage = selectedStage;
        const int oldPage = recordPage;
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
            recordPage = (recordPage + horizontalStep(keys) + chapterCount + 3) % (chapterCount + 3);
            if (keys.confirm) recordPage = recordPage==2 ? 0 : 2;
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
                if (mode == 0) chooseDelivery();
                else open(mode == 1 ? Screen::classes : Screen::code);
            }
            break;
        case Screen::map: mapStep(keys); break;
        case Screen::delivery:
            select(keys, 4);
            if (keys.back) open(Screen::profiles, journal.save.selected);
            else if (keys.confirm) {
                if (choice == 0) begin(*profile().run);
                else if (choice == 1) { replacing = false; open(Screen::restart); }
                else if (choice == 2) routeBook(stageIndex(profile().run->stageId));
                else open(Screen::profiles, journal.save.selected);
            }
            break;
        case Screen::restart:
            select(keys, 2);
            if (keys.back || (keys.confirm && choice == 0)) {
                if (replacing) routeBook(selectedStage);
                else chooseDelivery();
            } else if (keys.confirm) begin(Snapshot{.stageId = content::stages[selectedStage].id});
            break;
        case Screen::play: {
            const bool flying=campaign->channel();
            const bool wasFighting = campaign->baron.active();
            if (keys.pause || keys.back) { pause(); break; }
            // Wait for intent at a start or a restored flag. An A held
            // over from the menu should never start the clock or a hazard.
            if (waitingForMove && !keys.confirm && !keys.dash && !keys.move && !keys.vertical) break;
            waitingForMove = false;
#ifdef BARRELWING_SDL2
            previous=campaign->courier;
#endif
            const int deaths = campaign->progress.deaths;
            campaign->step({keys.move, keys.confirm, keys.jumpHeld, keys.dash, keys.vertical});
            waitingForMove = deaths != campaign->progress.deaths;
            followCourier(waitingForMove);
#ifdef BARRELWING_SDL2
            if (waitingForMove) previous.reset();
#endif
            if (wasFighting != campaign->baron.active())
                audio.track(campaign->baron.active() ? "boss" : campaign->stage.theme);
            if (noticeTicks>0) --noticeTicks;
            if (hurtFrames) --hurtFrames;
            for (const auto& event : campaign->cues) {
                const auto cue = event.cue;
                audio.play(cue);
                if (cue == Campaign::Cue::hurt) hurtFrames = 12;
                if (cue == Campaign::Cue::defeat) { hurtFrames = 0; flashes = {}; }
                flash(event);
                auto notify=[&](std::string_view message,SDL_Color tint) {
                    notice=message; noticeColor=tint; noticeTicks=54;
                };
                switch (cue) {
                case Campaign::Cue::magic: {
                    const auto power = campaign->pickup;
                    if (!flying && campaign->channel()) notify(padLabels() ? "TAP A TO RISE" : "TAP SPACE TO RISE",cyan);
                    else if (power=="swift") notify(flying ? "SWIFT ON LANDING" : "SPEED BOOST",gold);
                    else if (power=="triple") notify("EXTRA FLAP",cyan);
                    else if (power=="priority") notify("DOUBLE ACORN POINTS",gold);
                    else if (power=="magnet") notify("ACORN MAGNET",gold);
                    else if (power=="nova") notify("ACORN NOVA",gold);
                    else if (power=="shield") notify("SHIELD  ONE FREE HIT",cyan);
                    else if (power=="stormcoat") notify("COAT BLOCKS WEATHER",mint);
                    else if (power=="heart") notify("HEART",mint);
                    else if (flying) notify("WIND COVER",cyan);
                    break;
                }
                case Campaign::Cue::checkpoint: notify("FLAG  HEARTS FULL",cyan); break;
                case Campaign::Cue::unlock: notify("GATE OPEN!",mint); break;
                case Campaign::Cue::letter: notify(campaign->lettersLeft() ? "LETTER  +250" : "MAIL READY! GO DOWN",gold); break;
                case Campaign::Cue::block: notify("SHIELD BLOCK",cyan); break;
                case Campaign::Cue::hurt: notify("OUCH  -1 HEART",{255,145,135,255}); break;
                case Campaign::Cue::defeat: notify("BACK IN ACTION",gold); break;
                case Campaign::Cue::life: notify("EXTRA LIFE",gold); break;
                case Campaign::Cue::gem: notify("GEM  +300",cyan); break;
                case Campaign::Cue::stomp:
                    if (campaign->pickup!="nova") notify("SMASH!",gold);
                    break;
                default: break;
                }
            }
            if (campaign->status == Campaign::Status::cleared) {
                scoreRecord = campaign->progress.score > profile().best(campaign->stage.id);
                profile().finish(*campaign);
                journal.enqueue();
                const bool final = stageIndex(campaign->stage.id) == stageCount - 1;
                finaleTick = 0;
                open(final ? Screen::ending : Screen::results);
                audio.track(final ? "ending" : "title");
            } else if (campaign->status == Campaign::Status::gameOver) {
                // Closing the game at this prompt is equivalent to Continue.
                profile().run = campaign->continuation();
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
        case Screen::ending:
            if (keys.confirm || keys.back || keys.pause) open(Screen::results);
            break;
        case Screen::results:
        case Screen::defeat: {
            const bool next = hasNext();
            select(keys, next ? 3 : 2);
            if (keys.back || (keys.confirm && choice == (next ? 2 : 1))) {
                routeBook(stageIndex(campaign->stage.id));
            } else if (keys.confirm) {
                if (next && choice == 0) begin(Snapshot{.stageId = content::stages[stageIndex(campaign->stage.id)+1].id});
                else if (screen == Screen::results) begin(Snapshot{.stageId = campaign->stage.id});
                else {
                    campaign->continueDelivery();
                    waitingForMove = true;
                    followCourier(true);
                    persist();
                    audio.track(campaign->stage.theme);
                    open(Screen::play);
                }
            }
            break;
        }
        }
        if (origin != Screen::play && origin != Screen::race && origin != Screen::fight &&
            (mode == 0 || origin == Screen::title || origin == Screen::records || origin == Screen::settings)) {
            if (screen != origin || (origin == Screen::settings && keys.confirm))
                audio.play(Campaign::Cue::confirm);
            else if (choice != oldChoice || selectedStage != oldStage || recordPage != oldPage)
                audio.play(Campaign::Cue::cursor);
        }
        audio.update();
        return true;
    }

    bool shutdown() { return !finish(true); }

    void draw([[maybe_unused]] float phase=1.f) {
#ifdef BARRELWING_FRONTEND_TEST
        labels.clear();
#endif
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
        const float top = campaign ? std::lerp(previousTop, viewTop, screen == Screen::play ? std::clamp(phase, 0.f, 1.f) : 1.f) : 0.f;
        backdrop(camera,top);
        if (campaign) drawStage(camera, top, shown);
        if (recovering) {
            fill(0,0,width,height,{10,14,32,130});
            panel(30, 53, 420, 254);
            text("SAVE FAILED", 240, 78, gold, 2, true);
            text(journal.newerSave() ? "Newer save found. Reopen to use it." :
                 "Keep the game open to retry.",240,111,cream,1,true);
            menu(143, {"RETRY SAVE", "GO BACK", "EXIT WITHOUT SAVING"}, recoveryChoice);
            if (recoveryChoice==2) text("Exiting will lose unsaved progress.",240,247,gold,1,true);
            text(padLabels()?"A SELECT    B GO BACK":"ENTER SELECT    ESC GO BACK",240,278,cyan,1,true);
        } else switch (screen) {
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
            text(padLabels() ? "A SELECT    B MAIN MENU" : "ENTER SELECT    ESC MAIN MENU",240,287,gold,1,true);
            break;
        case Screen::map: drawMap(); break;
        case Screen::delivery: drawResume(); break;
        case Screen::restart:
            panel(32, 72, 416, 217);
            text("REPLACE SAVED RUN?", 240, 95, cream, 2, true);
            text(saveSummary(journal.save.selected), 240, 132, cyan, 1, true);
            text("Start " + std::string(content::stages[selectedStage].title) + " from the beginning?", 240, 154, cream, 1, true);
            menu(193, {"KEEP SAVED RUN", "START OVER"});
            break;
        case Screen::play: hud(); break;
        case Screen::pause: drawPause(); break;
        case Screen::results: case Screen::defeat: drawReport(); break;
        case Screen::ending: drawEnding(); break;
        }
        if(journal.save.showFps && fps>0) {
            fill(404,0,76,13,{12,22,42,255});
            text(std::to_string(fps)+" FPS",442,3,cyan,1,true);
        }
        if (!recovering) {
            if (journal.failed()) text(journal.newerSave() ? "NEWER SAVE FOUND" : "SAVE UNAVAILABLE", 346, 347, gold);
            else if (journal.saving()) text("SAVING...",396,348,gold);
        }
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
