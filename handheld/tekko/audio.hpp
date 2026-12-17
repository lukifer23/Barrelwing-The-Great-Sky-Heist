// SDL2 callback owns playback cursors. No disk access or allocation on the mixer thread.
class Audio {
    struct Clip {
        std::vector<Sint16> samples;
        size_t cursor = 0;
    };
    SDL_AudioDeviceID device = 0;
    std::array<Clip, std::size(content::cues)> effects;
    Clip title, forest;
    Clip* music = nullptr;
    bool muted = false;

    static Clip load(const Path& file) {
        const auto input = resource(file.filename().string());
        const auto bytes = input.size();
        if (bytes <= 0 || bytes > 8*1024*1024 || bytes % 2) throw std::runtime_error("Invalid music file");
        Clip clip;
        clip.samples.resize(size_t(bytes)/2);
        SDL_memcpy(clip.samples.data(), input.data(), bytes);
        return clip;
    }
    static void render(void* user, Uint8* buffer, int bytes) {
        auto& self = *static_cast<Audio*>(user);
        auto* dst = reinterpret_cast<Sint16*>(buffer);
        for (int i=0; i<bytes/2; ++i) {
            int mixed = 0;
            if (auto* song = self.music) {
                mixed = song->samples[song->cursor++] * 38;
                if (song->cursor == song->samples.size()) song->cursor = 0;
            }
            for (auto& fx : self.effects)
                if (fx.cursor < fx.samples.size()) mixed += fx.samples[fx.cursor++] * 55;
            dst[i] = self.muted ? 0 : Sint16(std::clamp(mixed / 100, -32768, 32767));
        }
    }
public:
    explicit Audio(const Path& dir) : title(load(dir/"title.pcm")), forest(load(dir/"forest.pcm")) {
        for (size_t i=0; i<effects.size(); ++i) {
            SDL_AudioSpec spec{};
            Uint8* data = nullptr;
            Uint32 bytes = 0;
            auto file = dir / (std::string(content::cues[i]) + ".wav");
            const auto waveBytes = resource(file.filename().string());
            check(SDL_LoadWAV_RW(SDL_RWFromConstMem(waveBytes.data(), int(waveBytes.size())), 1, &spec, &data, &bytes), "Load cue");
            std::unique_ptr<Uint8, decltype(&SDL_FreeWAV)> wave(data, SDL_FreeWAV);
            check(spec.channels == 1 && spec.freq == 22050 && spec.format == AUDIO_S16LSB && bytes && !(bytes%2), "Expected mono S16 cue");
            auto& fx = effects[i];
            fx.samples.resize(bytes/2);
            SDL_memcpy(fx.samples.data(), data, bytes);
            fx.cursor = fx.samples.size();
        }
        SDL_AudioSpec want{};
        want.format=AUDIO_S16LSB; want.freq=22050; want.channels=1; want.samples=512;
        want.callback=render; want.userdata=this;
        if (SDL_InitSubSystem(SDL_INIT_AUDIO)==0) device=SDL_OpenAudioDevice(nullptr,0,&want,nullptr,0);
        if (device) {
            SDL_Log("Audio driver %s",SDL_GetCurrentAudioDriver());
            SDL_PauseAudioDevice(device,0);
        }
        else SDL_Log("Audio unavailable: %s",SDL_GetError());
    }
    ~Audio() { if (device) SDL_CloseAudioDevice(device); }
    void play(Campaign::Cue cue) {
        if (!device) return;
        SDL_LockAudioDevice(device);
        effects[size_t(cue)].cursor=0;
        SDL_UnlockAudioDevice(device);
    }
    void track(std::string_view name) {
        if (!device) return;
        auto* song = name=="title" ? &title : &forest;
        SDL_LockAudioDevice(device);
        if (music!=song) { music=song; song->cursor=0; }
        SDL_UnlockAudioDevice(device);
    }
    void update() {}
    void toggleMute() {
        if (!device) return;
        SDL_LockAudioDevice(device); muted=!muted; SDL_UnlockAudioDevice(device);
    }
};
