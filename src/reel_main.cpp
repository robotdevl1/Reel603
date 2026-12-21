// reel603: Get Bass in a window, on the core's shell (app::run, core
// src/core/app/run.cpp) with Reel603's module (src/reel/reel_module.h;
// core split phase 3, docs/plans/CORE_SPLIT.md). Our code (MIT).
#include "core/app/game_module.h"
#include "reel/reel_module.h"
#include <SDL3/SDL_main.h>   // Windows: WinMain calls our main; Android: SDL's activity calls it

int main(int argc, char** argv) {
    // never freed: threads of the game may outlive run, as the board's
    reel::Module& game = *new reel::Module;
    return app::run(game, argc, argv);
}
