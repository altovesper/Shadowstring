#pragma once

namespace ss {

// Device settings (ERD table `settings`). Only the fields this build uses.
struct Settings {
    bool reducedMotion = false;
    float shakeScale = 1.0f;
    bool debugOverlay = false;

    float effectiveShake() const { return reducedMotion ? 0.0f : shakeScale; }
};

}  // namespace ss
