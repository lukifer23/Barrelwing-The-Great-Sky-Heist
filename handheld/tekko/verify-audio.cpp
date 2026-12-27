// Run the same sound bank used by the SDL callback, without a sound device.
#define BARRELWING_SDL2
#include "../native/desktop.cpp"

using Cue = Campaign::Cue;

int main() {
    check(SDL_Init(SDL_INIT_EVENTS)==0, "Events");
    SoundBank bank;
    std::vector<Sint16> mix(22050*2);
    int high = 0;
    for (size_t i=0; i<std::size(content::cues); ++i) {
        bank.play(Cue(i));
        bank.mix(mix);
        int peak = 0;
        for (int v : mix) peak = std::max(peak,std::abs(v));
        check(!mix.front() && !mix.back() && peak > 1200, "Silent or discontinuous effect");
    }
    SoundBank control;
    // A second same-tick pickup should not double the amplitude.
    for (int i=0; i<8; ++i) bank.play(Cue::coin);
    control.play(Cue::coin);
    auto single = mix;
    bank.mix(mix);
    control.mix(single);
    check(mix==single, "Repeated cue stacked");
    for (auto track : content::tracks) {
        SoundBank song;
        song.track(track);
        const size_t length = resource(std::string(track)+".pcm").size()/2;
        mix.resize(length+3);
        song.mix(mix);
        check(mix[0]==0 && mix[length-1]==0 && mix[0]==mix[length] && mix[2]==mix[length+2],
              "Music loop pop or skipped sample");
        double power = 0;
        for (size_t j=0; j<length; ++j) power += double(mix[j])*mix[j];
        const auto level = std::sqrt(power/length);
        check(level > 1500 && level < 2100, "Inconsistent music level");
    }
    mix.resize(512);
    bank.track("forest");
    control.track("forest");
    bank.mix(mix);
    control.mix(mix);
    bank.track("storm");
    bank.mix(mix);
    control.mix(single);
    check(mix.front()==single.front() && mix.back()!=single[mix.size()-1], "Missing music crossfade");
    for (int block=0; block<500; ++block) {
        if (block%31==0) bank.track(content::tracks[(block/31)%std::size(content::tracks)]);
        for (int j=0; j<5; ++j) bank.play(Cue((block+j)%std::size(content::cues)));
        bank.mix(mix);
        for (int v : mix) high = std::max(high,std::abs(v));
    }
    check(high < 31600 && high > 10000, "Peak limiter");
    bank.toggleMute();
    bank.mix(mix);
    bank.mix(mix);
    check(std::ranges::all_of(mix,[](int v){return v==0;}), "Mute leaked sound");
    bank.background(true);
    bank.background(false);
    bank.mix(mix);
    check(std::ranges::all_of(mix,[](int v){return v==0;}), "Focus gain overrode mute");
    bank.toggleMute();
    bank.mix(mix);
    check(std::ranges::any_of(mix,[](int v){return v!=0;}), "Unmute failed");
    bank.background(true);
    bank.mix(mix);
    bank.mix(mix);
    check(std::ranges::all_of(mix,[](int v){return v==0;}), "Background sound");
    bank.background(false);
    bank.mix(mix);
    check(std::ranges::any_of(mix,[](int v){return v!=0;}), "No audio after returning");
    SDL_Quit();
    std::cout << std::size(content::cues) << " cues, " << std::size(content::tracks)
              << " loops, crossfades and mute passed. Overlap peak " << high << "/32767\n";
}
