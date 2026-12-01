// this will use the level_base class

#pragma once

#include "level/level_base.h" // level base class
#include "render/IRenderer.h"
#include "input/IInput.h"
#include <string>
#include <cstddef>

namespace brickbreakers { 
    
    // Level1 is the concrete scene for Breakout.
    // It inherits the object container, collision system and per-frame update
    // from LevelBase; here we only load the actual entities and their sprites.

    class Level1 : public aurora::LevelBase { 

        private: 

            // data for this level

            int player_lifes; 
            int bricks; 


        public: 

            Level1(const std::string& level_name,
                IRenderer* renderer,
                aurora::IInput* input);

            ~Level1() override;

            // Overrides LevelBase::loadLevel(): registers sprite paths and
            // creates the player, ball and bricks for this level.
            void loadLevel() override;
            void update() override; 

            // Propietary apis
            void resetLevel(); 


            // Builds the brick grid. Kept separate so loadLevel() stays readable.
            void buildBrickGrid();
            void removeAllBricks();     

            // Token for the "player_died" subscription. Sentinel means "never subscribed".
            static constexpr std::size_t kInvalidToken = static_cast<std::size_t>(-1);
            std::size_t player_died_event = kInvalidToken;

            // Set by the handler; consumed OUTSIDE flush() in update().
            bool reset_requested_ = false;
    }; 

    
    /* end namespace brickbreakers */
}