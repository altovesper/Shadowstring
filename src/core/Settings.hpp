#pragma once

#include <string>

namespace ss {

// Device settings (ERD table `settings`). Only the fields this build uses.
struct Settings {
    bool reducedMotion = false;
    float shakeScale = 1.0f;
    // Mixer levels, 0..1 in 10% steps: everything, then music and effects under it.
    float masterVolume = 0.8f;
    float musicVolume = 0.7f;
    float sfxVolume = 0.8f;
    bool debugOverlay = false;
    bool devTools = false;  // --dev / ?dev: F6 shortcuts for captures, off for players
    std::string startRoom = "room.camp_01";

    float effectiveShake() const { return reducedMotion ? 0.0f : shakeScale; }
};

}  // namespace ss
