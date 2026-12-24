#include <cstdlib>
#include <cstring>
#include <exception>
#include <string>

#include "core/Game.hpp"
#include "core/Input.hpp"
#include "raylib.h"

#if defined(__EMSCRIPTEN__)
#include <emscripten/emscripten.h>

// Called by the page: on-screen touch buttons and focus loss in embed mode.
extern "C" {
EMSCRIPTEN_KEEPALIVE void ss_touch(int button, int down) {
    ss::setTouchButton(static_cast<ss::TouchButton>(button), down != 0);
}
EMSCRIPTEN_KEEPALIVE void ss_pause() { ss::requestPauseFromPage(); }
}
#endif

namespace {

std::string dataRootNextToExecutable() {
#if defined(__EMSCRIPTEN__)
    return "/gamedata/";
#else
    return std::string(GetApplicationDirectory()) + "gamedata/";
#endif
}

}  // namespace

int main(int argc, char** argv) {
    ss::GameOptions options;
    options.dataRoot = dataRootNextToExecutable();
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--frames") == 0 && i + 1 < argc) options.maxFrames = std::atoi(argv[++i]);
        else if (std::strcmp(argv[i], "--world") == 0) options.startInWorld = true;
        else if (std::strcmp(argv[i], "--debug") == 0) options.debugOverlay = true;
        else if (std::strcmp(argv[i], "--dev") == 0) options.devTools = true;
        else if (std::strcmp(argv[i], "--embed") == 0) options.embed = true;
        else if (std::strcmp(argv[i], "--room") == 0 && i + 1 < argc) {
            options.startRoom = argv[++i];
            options.startInWorld = true;
        } else if (std::strcmp(argv[i], "--script") == 0 && i + 1 < argc) options.inputScript = argv[++i];
        else if (std::strcmp(argv[i], "--data") == 0 && i + 1 < argc) options.dataRoot = argv[++i];
        else if (std::strcmp(argv[i], "--capture") == 0 && i + 2 < argc) {
            options.captureFrame = std::atoi(argv[++i]);
            options.captureFile = argv[++i];
        }
    }
#if defined(__EMSCRIPTEN__)
    // The browser owns the loop and main() returns early, so the game must
    // outlive this stack frame.
    auto* game = new ss::Game(options);
    game->run();
    return 0;
#else
    try {
        ss::Game game(options);
        game.run();
    } catch (const std::exception& e) {
        TraceLog(LOG_ERROR, "%s", e.what());
        return 1;
    }
    return 0;
#endif
}
