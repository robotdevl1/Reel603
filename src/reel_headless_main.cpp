// reel603_headless: Get Bass on the core's headless tool (app::headless,
// core src/core/tools/headless.cpp): the board with no window, for tests and
// studies. Our code (MIT).
#include "core/app/headless.h"
#include "reel/reel_module.h"

int main(int argc, char** argv) {
    // never freed, as the window's (the game's threads may outlive the run)
    reel::Module& game = *new reel::Module;
    return app::headless(game, argc, argv);
}
