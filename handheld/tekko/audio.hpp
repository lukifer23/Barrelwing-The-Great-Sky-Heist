// SDL2's callback and the offline mixer test use the same fixed voice bank.
// No file access, locks or allocations in mix(). All samples are mono 22050 Hz.
class SoundBank {
    using Cue = Campaign::Cue;
    struct Voice {
        std::span<const Sint16> samples;
        size_t cursor = 0;
        int fade = 0;
        bool active() const { return cursor < samples.size(); }
    };
    struct Song {
        std::string_view pcm;
        size_t cursor = 0;
        int next() {
            Sint16 value;
            // Embedded resources need not start at an aligned address.
            SDL_memcpy(&value, pcm.data() + cursor, sizeof value);
            cursor += sizeof value;
            if (cursor == pcm.size()) cursor = 0;
            return value;
        }
    };
    static constexpr int crossfade = 2646; // 120 ms
    static constexpr int release = 88;
    std::array<std::vector<Sint16>, std::size(content::cues)> effects;
    std::array<std::string_view, std::size(content::tracks)> tracks;
    std::array<Voice,8> voices{};
    Song music, previous;
    int transition = 0;
    int volume = release;
    bool muted = false, suspended = false;

    static Sint16 limit(int sample) {
        // Preserve quiet sounds. Roll off simultaneous peaks smoothly.
        constexpr int knee = 24000, headroom = 7600;
        const int over = std::abs(sample) - knee;
        if (over <= 0) return Sint16(sample);
        const int level = knee + over * headroom / (over + headroom);
        return Sint16(sample < 0 ? -level : level);
    }
public:
    SoundBank() {
        static_assert(size_t(Cue::land) + 1 == std::size(content::cues));
        for (size_t i = 0; i < tracks.size(); ++i) {
            tracks[i] = resource(std::string(content::tracks[i]) + ".pcm");
            if (tracks[i].empty() || tracks[i].size() % sizeof(Sint16)) throw std::runtime_error("Invalid music file");
        }
        for (size_t i = 0; i < effects.size(); ++i) {
            SDL_AudioSpec spec{};
            Uint8* data = nullptr;
            Uint32 bytes = 0;
            const auto waveBytes = resource(std::string(content::cues[i]) + ".wav");
            check(SDL_LoadWAV_RW(SDL_RWFromConstMem(waveBytes.data(), int(waveBytes.size())), 1, &spec, &data, &bytes), "Load cue");
            std::unique_ptr<Uint8, decltype(&SDL_FreeWAV)> wave(data, SDL_FreeWAV);
            check(spec.channels == 1 && spec.freq == 22050 && spec.format == AUDIO_S16LSB && bytes && !(bytes%2), "Expected mono S16 cue");
            effects[i].resize(bytes/2);
            SDL_memcpy(effects[i].data(), data, bytes);
        }
    }
    void play(Cue cue) {
        const auto& sample = effects[size_t(cue)];
        Voice* slot = nullptr;
        for (auto& v : voices) {
            if (!v.active()) slot = &v;
            else if (v.samples.data() == sample.data()) {
                // A nova can send several same-frame hits. Play one, then
                // let a later retrigger fade the previous tail without a pop.
                if (v.cursor < release) return;
                if (!v.fade) v.fade = release;
            }
        }
        if (!slot) slot = &*std::ranges::max_element(voices, {}, &Voice::cursor);
        *slot = Voice{sample};
    }
    void track(std::string_view name) {
        const auto it = std::ranges::find(content::tracks, name);
        if (it == std::end(content::tracks)) throw std::runtime_error("Missing track");
        const auto song = tracks[it - content::tracks];
        if (music.pcm.data() == song.data()) return;
        previous = music;
        transition = previous.pcm.empty() ? 0 : crossfade;
        music = {song};
    }
    void toggleMute() { muted = !muted; }
    void background(bool away) { suspended = away; }
    void mix(std::span<Sint16> output) {
        for (auto& out : output) {
            int song = music.pcm.empty() ? 0 : music.next();
            if (transition) {
                song = (song * (crossfade-transition) + previous.next() * transition) / crossfade;
                --transition;
            }
            int mixed = song * 40;
            for (auto& v : voices) if (v.active()) {
                int sample = v.samples[v.cursor++];
                if (v.fade) {
                    sample = sample * v.fade / release;
                    if (!--v.fade) v = {};
                }
                mixed += sample * 55;
            }
            if (muted || suspended) volume = std::max(0,volume-1);
            else volume = std::min(release,volume+1);
            out = limit(mixed / 100) * volume / release;
        }
    }
};

class Audio {
    SoundBank bank;
    SDL_AudioDeviceID device = 0;
    bool initialized = false;
    struct Lock {
        SDL_AudioDeviceID device;
        explicit Lock(SDL_AudioDeviceID id) : device(id) { SDL_LockAudioDevice(device); }
        ~Lock() { SDL_UnlockAudioDevice(device); }
    };
    static void render(void* user, Uint8* buffer, int bytes) {
        static_cast<Audio*>(user)->bank.mix({reinterpret_cast<Sint16*>(buffer), size_t(bytes)/2});
    }
public:
    explicit Audio(const Path&) {
        SDL_AudioSpec want{};
        want.format=AUDIO_S16LSB; want.freq=22050; want.channels=1; want.samples=512;
        want.callback=render; want.userdata=this;
        initialized = SDL_InitSubSystem(SDL_INIT_AUDIO)==0;
        if (initialized) device=SDL_OpenAudioDevice(nullptr,0,&want,nullptr,0);
        if (device) {
            SDL_Log("Audio driver %s",SDL_GetCurrentAudioDriver());
            SDL_PauseAudioDevice(device,0);
        }
        else SDL_Log("Audio unavailable: %s",SDL_GetError());
    }
    ~Audio() {
        if (device) SDL_CloseAudioDevice(device);
        if (initialized) SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
    void play(Campaign::Cue cue) {
        if (!device) return;
        Lock lock(device);
        bank.play(cue);
    }
    void track(std::string_view name) {
        if (!device) return;
        Lock lock(device);
        bank.track(name);
    }
    void update() {}
    void background(bool away) {
        if (!device) return;
        Lock lock(device);
        bank.background(away);
    }
    void toggleMute() {
        if (!device) return;
        Lock lock(device);
        bank.toggleMute();
    }
};
