#pragma once

#include <string>

namespace ss {

// Device settings (ERD table `settings`). Only the fields this build uses.
struct Settings {
    bool reducedMotion = false;
    float shakeScale = 1.0f;
    float volume = 0.8f;    // kept and shown; this build has no audio yet
    bool debugOverlay = false;
    bool devTools = false;  // --dev / ?dev: F6 shortcuts for captures, off for players
    std::string startRoom = "room.camp_01";

    float effectiveShake() const { return reducedMotion ? 0.0f : shakeScale; }
};

}  // namespace ss
