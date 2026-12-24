#pragma once

namespace ss {

class WorldSim;
struct Settings;
struct Viewport;

struct FrameStats {
    float frameMs = 0.0f;     // wall time between frames
    float updateMs = 0.0f;    // simulation ticks this frame
    float renderMs = 0.0f;    // drawing this frame (CPU side)
    int ticksThisFrame = 0;
    int fps = 0;
};

FrameStats& frameStats();
void drawDebugPanel(const WorldSim& world, const Viewport& vp, const Settings& settings);

}  // namespace ss
