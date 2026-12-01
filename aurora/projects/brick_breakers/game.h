//  Game instance: owns the concrete level(s) and runs the main loop.
#pragma once

#include "gameloop/game_engine.h"
#include "render/IRenderer.h"
#include "input/IInput.h"

namespace brickbreakers {

    // Concrete game. Inherits window/loop plumbing from aurora::GameEngine
    // and wires up the actual Breakout level(s).
    class Game : public aurora::GameEngine {

        public:

            Game(int height, int width, IRenderer* renderer, aurora::IInput* input);

            ~Game() override;

            // Overrides the base loop: builds the level and drives it each frame.
            void runEngine() override;
    };

    /* end namespace brickbreakers */
}