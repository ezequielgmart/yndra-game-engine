
#pragma once  // avoid this being included twice


#include "render/IRenderer.h" // need the full IRenderer type to call its methods
#include "input/IInput.h"   // <-- ADD: Game receives and forwards input

// #include <string>
#include <vector>
#include <memory>  // for std::unique_ptr 
#include "game_objs/game_obj.h"



// all the needed for the main game loop
namespace aurora { 

    class GameEngine { 

        private: 
            
            // info needed to start the window
            int height_; 
            int width_; 

            IRenderer* renderer_ = nullptr;   // NOT owned by Game; just a reference
            IInput*    input_    = nullptr;   // NOT owned by Game; just a reference
            

            // save by pointer, no actual value
            // in that way each element (player, ball, etc... ) y onUpdate() calls the right override (because of that it was named virtual in the first place)  Ownership belongs to Game.
            std::vector<std::unique_ptr<GameObject>> game_objs_;
            
            // Iterates all object pairs and resolves overlaps.
            void checkCollisions();

        public:  
            // Constructor receives renderer AND input (both not owned).
            GameEngine(int height, int width, IRenderer* renderer, IInput* input);
            
            virtual ~GameEngine(); // destructor

            int getHeight() const;
            int getWidth() const;

            // Accessors for the (non-owned) renderer and input, so a concrete
            // game/level can use them without touching the private members.
            IRenderer* getRenderer() const { return renderer_; }
            IInput*    getInput()    const { return input_; }


            virtual void runEngine(); 

            // void update();   // per-frame logic + rendering

            // void renderScenario(); // This method belongs to the break-out game TODO: move to scene logic

    }; 


} // namespace aurora

