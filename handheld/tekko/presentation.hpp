#pragma once
#include <algorithm>
#include <cmath>

namespace bw {
// Render only continuous movement between ticks. Never blend through a
// respawn, a direction reversal or a collision. Jump height stays immediate.
inline float scrollSample(float previous, float current, float velocity, float phase) {
    const float change=current-previous;
    if (change*velocity<=0 || std::abs(change-velocity/60.f)>.01f) return current;
    return previous+change*std::clamp(phase,0.f,1.f);
}

struct StickVertical {
    int direction=0;
    int sample(float y) {
        if (std::abs(y)>.52f) direction=y>0 ? 1 : -1;
        else if (y*direction<.35f) direction=0;
        return direction;
    }
};
}
