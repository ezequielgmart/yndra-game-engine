#include "game.h"
#include "render/SDLRenderer.h"
#include "input/SDLInput.h"

// Entry point for the brick_breakers project.

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    const int WIDTH = 800, HEIGHT = 600;

    SDLRenderer renderer;
    if (!renderer.init("Aurora engine", WIDTH, HEIGHT))
        return 1;

    aurora::SDLInput input;                               // concrete input backend
    brickbreakers::Game game{HEIGHT, WIDTH, &renderer, &input};
    game.runEngine();

    renderer.shutdown();
    return 0;
}