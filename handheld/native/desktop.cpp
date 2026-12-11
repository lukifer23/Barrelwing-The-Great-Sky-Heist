#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "acorn_trail.hpp"
#include "journal.hpp"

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
            std::ifstream file(directory / (std::string(spec.key) + ".rgba"), std::ios::binary);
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
            check(SDL_UpdateTexture(texture, nullptr, pixels.data(), w * 4), "Upload texture");
            SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
            images.emplace(spec.key, Image{texture, float(spec.frameWidth), float(spec.frameHeight), spec.frames});
        }
    }
    ~Art() { for (auto& entry : images) SDL_DestroyTexture(entry.second.texture); }

    void draw(std::string_view key, float x, float y, float w, float h, int frame = 0, bool flip = false) const {
        const auto& image = images.at(key);
        const SDL_FRect source{float(frame % image.frames) * image.w, 0, image.w, image.h};
        const SDL_FRect destination{std::round(x), std::round(y), w, h};
        SDL_RenderTextureRotated(renderer, image.texture, &source, &destination, 0, nullptr, flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    }
    void sprite(std::string_view key, float x, float bottom, int frame = 0) const {
        const auto& image = images.at(key);
        draw(key, x - image.w / 2, bottom - image.h, image.w, image.h, frame);
    }
    void tile(std::string_view key, float x, float y, float w, float h) const {
        const SDL_FRect destination{std::round(x), std::round(y), w, h};
        SDL_RenderTextureTiled(renderer, images.at(key).texture, nullptr, 1, &destination);
    }
};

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

struct Buttons {
    bool confirm = false, back = false, pause = false, up = false, down = false, jumpHeld = false, dash = false, mute = false;
    float move = 0, vertical = 0;
};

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
        case SDL_SCANCODE_J: edges.dash = true; break;
        case SDL_SCANCODE_P: edges.pause = true; break;
        case SDL_SCANCODE_UP: case SDL_SCANCODE_W: edges.up = true; break;
        case SDL_SCANCODE_DOWN: case SDL_SCANCODE_S: edges.down = true; break;
        case SDL_SCANCODE_M: edges.mute = true; break;
        default: break;
        }
    }
    Buttons take(bool playing) {
        Buttons result = edges;
        edges = {};
        const bool* keys = SDL_GetKeyboardState(nullptr);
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

class Game {
    enum class Screen { title, profiles, delivery, restart, play, pause, results, defeat };
    SDL_Renderer* renderer;
    Art art;
    Audio audio;
    Journal journal;
    Controls controls;
    std::optional<Campaign> campaign;
    Screen screen = Screen::title;
    int choice = 0;
    bool recovering = false, exiting = false;
    int recoveryChoice = 0;

    bool finish(bool quit) {
        if (screen == Screen::play) pause();
        else if (screen == Screen::pause) persist();
        else if (journal.failed()) journal.enqueue();
        exiting = quit;
        recovering = !journal.flush();
        recoveryChoice = 0;
        if (recovering) return true;
        if (quit) return false;
        campaign.reset();
        open(Screen::delivery);
        audio.track("title");
        return true;
    }

    Profile& profile() { return journal.save.profiles[journal.save.selected]; }
    void open(Screen target, int focus = 0) { screen = target; choice = focus; }
    void select(Buttons k, int count) { choice = (choice + int(k.down) - int(k.up) + count) % count; }
    void begin(const Snapshot& saved) { campaign.emplace(saved); persist(); audio.track("forest"); open(Screen::play); }
    void pause() { persist(); open(Screen::pause); }
    void persist() {
        if (campaign->status != Campaign::Status::playing) return;
        profile().run = campaign->progress;
        journal.enqueue();
        campaign->acknowledgeSave();
    }

    void text(std::string_view label, float x, float y, SDL_Color color = cream, float scale = 1, bool center = false) {
        if (center) x -= float(label.size()) * 4 * scale;
        SDL_SetRenderScale(renderer, scale, scale);
        SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
        SDL_RenderDebugText(renderer, std::floor(x / scale), std::floor(y / scale), std::string(label).c_str());
        SDL_SetRenderScale(renderer, 1, 1);
    }
    void panel(float x, float y, float w, float h) {
        const SDL_FRect box{x, y, w, h};
        SDL_SetRenderDrawColor(renderer, 20, 26, 46, 245);
        SDL_RenderFillRect(renderer, &box);
        SDL_SetRenderDrawColor(renderer, 240, 192, 96, 255);
        SDL_RenderRect(renderer, &box);
    }
    void menu(int y, std::initializer_list<std::string> lines) {
        int index = 0;
        for (const auto& line : lines) {
            text(index == choice ? ">" : " ", 77, float(y), gold, 2);
            text(line, 101, float(y), index == choice ? gold : cream, 2);
            ++index;
            y += 31;
        }
    }
    std::string profileLabel(int index) const {
        const auto& p = journal.save.profiles[index];
        return std::to_string(index + 1) + (p.run ? " DELIVERY SAVED" : p.bestScore ? " TRAIL CLEARED" : " NEW COURIER");
    }
    void drawStage(float camera, float top) {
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
            art.tile("vine", entity.x - camera - 8, entity.y - top, 16, entity.object.parameter);
        }
        for (const auto& entity : campaign->entities) {
            if (entity.removed || entity.x < camera - 120 || entity.x > camera + width + 120) continue;
            const auto& spec = entity.object;
            const float x = entity.x - camera, y = entity.y - top;
            switch (spec.kind) {
            case ObjectKind::decor: art.sprite(spec.name, x, y); break;
            case ObjectKind::enemy: art.sprite(spec.name, x, y, campaign->progress.ticks / 7); break;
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
                    SDL_RenderLine(renderer, x - 10, y, x - 7, y + 8);
                    SDL_RenderLine(renderer, x + 5, y, x + 8, y + 7);
                }
                break;
            case ObjectKind::barrelSpawner:
                art.draw("barrel", x - 8, y - 16, 16, 16);
                if (entity.timer < 31) text("!", x - 4, y - 31, gold);
                break;
            case ObjectKind::ladder: break;
            case ObjectKind::tutorial: break;
            }
        }
        for (const auto& barrel : campaign->barrels) {
            art.draw(barrel.variant == "fast" ? "barrel_fast" : "barrel", barrel.x - camera - 9, barrel.y - top - 9, 18, 18);
        }
        const auto& p = campaign->courier;
        const auto anim = campaign->isClimbing() ? content::pip_climb
            : !p.grounded ? content::pip_jump : std::abs(p.vx) > 8 ? content::pip_run : content::pip_idle;
        const auto frame = anim.first + (campaign->progress.ticks * anim.rate / 60) % (anim.last - anim.first + 1);
        art.draw("pip", p.x - camera - 28, p.y - top - 35, 57, 45, int(frame), p.facing < 0);
    }
    void hud() {
        panel(7, 7, 466, 40);
        for (int i = 0; i < 3; ++i) art.draw(i < campaign->progress.hearts ? "ui_heart" : "ui_heart_empty", 16 + i * 22, 17, 18, 15);
        if (campaign->hasShield()) art.draw("power_shield", 84, 16, 16, 16);
        text("LIVES " + std::to_string(campaign->progress.lives), 110, 18);
        text("ACORNS " + std::to_string(campaign->progress.coins), 182, 18, gold);
        text("FLAPS " + std::to_string(campaign->courier.flaps), 278, 18, cyan);
        text(campaign->dashReady() ? "DASH READY" : "RECHARGING", 359, 18);
        const auto hint = campaign->hint(controls.connected());
        if (!hint.empty()) {
            panel(8, 307, 464, 37);
            const auto split = hint.size() > 54 ? hint.rfind(' ', 54) : std::string_view::npos;
            text(hint.substr(0, split), 240, 315, gold, 1, true);
            if (split != std::string_view::npos) text(hint.substr(split + 1), 240, 329, gold, 1, true);
        }
    }
public:
    Game(SDL_Renderer* renderer, const Path& contentDir, const Path& saveDir)
        : renderer(renderer), art(renderer, contentDir), audio(contentDir), journal(saveDir) { audio.track("title"); }

    void handle(const SDL_Event& event) {
        const bool disconnected = controls.removed(event);
        controls.handle(event);
        if ((disconnected || event.type == SDL_EVENT_WILL_ENTER_BACKGROUND || event.type == SDL_EVENT_WINDOW_FOCUS_LOST) && screen == Screen::play) pause();
    }
    bool step() {
        const auto keys = controls.take(screen == Screen::play);
        if (recovering) {
            recoveryChoice = (recoveryChoice + 3 + int(keys.down) - int(keys.up)) % 3;
            if (keys.back || (keys.confirm && recoveryChoice == 1)) recovering = false;
            else if (keys.confirm && recoveryChoice == 0) return finish(exiting);
            else if (keys.confirm) return false;
            return true;
        }
        if (keys.mute) audio.toggleMute();
        switch (screen) {
        case Screen::title:
            select(keys, 2);
            if (keys.confirm && choice == 0) open(Screen::profiles, journal.save.selected);
            else if (keys.back || keys.confirm) return finish(true);
            break;
        case Screen::profiles:
            select(keys, 3);
            if (keys.back) open(Screen::title);
            else if (keys.confirm) { journal.save.selected = choice; journal.enqueue(); open(Screen::delivery); }
            break;
        case Screen::delivery:
            select(keys, profile().run || profile().bridgeUnlocked ? 3 : 2);
            if (keys.back) open(Screen::profiles, journal.save.selected);
            else if (keys.confirm) {
                if (choice == 0) begin(profile().run.value_or(Snapshot{}));
                else if (choice == 1 && profile().run) open(Screen::restart);
                else if (choice == 1 && profile().bridgeUnlocked) begin(Snapshot{.stageId = 2});
                else open(Screen::profiles, journal.save.selected);
            }
            break;
        case Screen::restart:
            select(keys, 2);
            if (keys.back || (keys.confirm && choice == 0)) open(Screen::delivery);
            else if (keys.confirm) begin(Snapshot{.stageId = profile().run->stageId});
            break;
        case Screen::play:
            if (keys.pause || keys.back) { pause(); break; }
            campaign->step({keys.move, keys.confirm, keys.jumpHeld, keys.dash, keys.vertical});
            for (const auto cue : campaign->cues) audio.play(cue);
            if (campaign->status == Campaign::Status::cleared) {
                if (campaign->stage.id == content::stages[0].id) {
                    profile().bridgeUnlocked = true;
                    profile().bestScore = std::max(profile().bestScore, campaign->progress.score);
                } else profile().bridgeBest = std::max(profile().bridgeBest, campaign->progress.score);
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
        case Screen::pause:
            select(keys, 3);
            if (keys.pause || keys.back || (keys.confirm && choice == 0)) open(Screen::play);
            else if (keys.confirm) return finish(choice == 2);
            break;
        case Screen::results:
        case Screen::defeat: {
            const bool next = screen == Screen::results && campaign->stage.id == content::stages[0].id;
            select(keys, next ? 3 : 2);
            if (keys.back || (keys.confirm && choice == (next ? 2 : 1))) {
                campaign.reset(); open(Screen::delivery); audio.track("title");
            } else if (keys.confirm) {
                if (next && choice == 0) begin(Snapshot{.stageId = content::stages[1].id});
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

    void draw() {
        SDL_SetRenderDrawColor(renderer, 8, 14, 24, 255);
        SDL_RenderClear(renderer);
        const float camera = campaign ? std::clamp(campaign->courier.x - width * 0.40f, 0.0f, std::max(0.0f, float(campaign->stage.width - width))) : 0;
        const float top = campaign && campaign->stage.height > height
            ? std::clamp(campaign->courier.y - height * 0.64f, -30.0f, float(campaign->stage.height - height)) : -26;
        art.tile("bg_forest_sky", 0, 0, width, height);
        art.tile("bg_forest_mountains", -std::fmod(camera * 0.16f, 256.0f), 111, width + 256, 172);
        art.tile("bg_forest_trees", -std::fmod(camera * 0.38f, 256.0f), 177, width + 256, 183);
        if (campaign) drawStage(camera, top);
        switch (screen) {
        case Screen::title:
            panel(43, 49, 394, 261);
            text("BARRELWING", 240, 75, cream, 3, true);
            text("THE GREAT SKY HEIST", 240, 114, gold, 2, true);
            art.draw("pip", 211, 130, 57, 45, SDL_GetTicks() / 100 % 8);
            menu(190, {"PLAY", "EXIT"});
            text("NATIVE CAMPAIGN PREVIEW", 240, 280, cyan, 1, true);
            break;
        case Screen::profiles:
            panel(58, 51, 364, 255);
            text("COURIER PROFILES", 240, 76, cream, 2, true);
            menu(119, {profileLabel(0), profileLabel(1), profileLabel(2)});
            text("PIP / SQUIRREL COURIER", 240, 257, gold, 1, true);
            break;
        case Screen::delivery:
            panel(58, 56, 364, 250);
            text("VERDANT CANOPY", 240, 80, cream, 2, true);
            text(profile().run && profile().run->stageId == 2 ? content::stages[1].title : content::stages[0].title, 240, 119, gold, 1, true);
            if (profile().run) menu(153, {"RESUME DELIVERY", "RESTART DELIVERY", "PROFILES"});
            else if (profile().bridgeUnlocked) menu(153, {"ACORN TRAIL", "BARREL BRIDGE", "PROFILES"});
            else menu(153, {"START DELIVERY", "PROFILES"});
            break;
        case Screen::restart:
            panel(53, 95, 374, 174);
            text("REPLACE CHECKPOINT?", 240, 116, cream, 2, true);
            menu(156, {"KEEP CHECKPOINT", "START OVER"});
            break;
        case Screen::play: hud(); break;
        case Screen::pause:
            panel(58, 70, 364, 221);
            text("PAUSED", 240, 94, cream, 2, true);
            menu(134, {"RESUME", "SAVE AND RETURN", "SAVE AND EXIT"});
            break;
        case Screen::results: case Screen::defeat: {
            panel(53, 51, 374, 244);
            const bool cleared = screen == Screen::results;
            text(cleared ? "DELIVERY COMPLETE" : "OUT OF LIVES", 240, 76, cream, 2, true);
            text("SCORE " + std::to_string(campaign->progress.score), 240, 115, gold, 2, true);
            text("ACORNS " + std::to_string(campaign->progress.coins), 240, 144, cyan, 1, true);
            if (cleared && campaign->stage.id == content::stages[0].id) menu(173, {"NEXT DELIVERY", "REPLAY", "RETURN"});
            else menu(173, {cleared ? "REPLAY" : "CONTINUE", "RETURN"});
            break;
        }
        }
        if (recovering) {
            panel(30, 60, 420, 240);
            text("SAVE FAILED", 240, 90, gold, 2, true);
            const int original = choice;
            choice = recoveryChoice;
            menu(132, {"RETRY SAVE", "GO BACK", "EXIT WITHOUT SAVING"});
            choice = original;
        } else if (journal.failed()) text("SAVE UNAVAILABLE", 346, 347, gold);
    }
};
}

#ifndef BARRELWING_FRONTEND_TEST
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
            Uint64 next = SDL_GetTicksNS();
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
                if (running) { game.draw(); SDL_RenderPresent(renderer); }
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
