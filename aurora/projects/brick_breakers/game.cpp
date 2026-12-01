//  Game instance where we wire up the levels.
#include "game.h"
#include "level1.h"
#include <memory>

namespace brickbreakers {

    Game::Game(int height, int width, IRenderer* renderer, aurora::IInput* input)
        : aurora::GameEngine(height, width, renderer, input) {}

    Game::~Game() = default;

    void Game::runEngine() {

        if (!getRenderer() || !getInput()) return;   // both are required

        // aurora::WorldEvents WorldEvents{};
        // Create the concrete level and hand it the (non-owned) renderer/input.
        auto level = std::make_unique<Level1>("level1", getRenderer(), getInput());

        // Load all entities (player, ball, bricks) and register sprite paths.
        level->loadLevel();

        bool running = true;
        while (running) {
            running = getRenderer()->pumpEvents(*getInput()); // single event pump
            level->update();                                  // per-frame logic + render
        }
    }

    /* end namespace brickbreakers */
}