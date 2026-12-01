#pragma once 

#include "render/IRenderer.h" // need the full IRenderer type to call its methods
#include "input/IInput.h"   // <-- ADD: Game receives and forwards input
#include <unordered_map>   
#include <functional>
#include <algorithm>
#include <vector>
#include <iostream>
#include <memory>  // for std::unique_ptr 
#include "game_objs/game_obj.h"

namespace aurora { 

    class LevelBase { 

    protected:
        template <typename T>
        void removeObjectsOfType() {
            game_objs_.erase(
                std::remove_if(game_objs_.begin(), game_objs_.end(),
                    [](const std::unique_ptr<GameObject>& obj) {
                        return dynamic_cast<T*>(obj.get()) != nullptr;
                    }),
                game_objs_.end());
        }

        private: 

            std::string level_name;
            
            IRenderer* renderer_ = nullptr;   // NOT owned by level; just a reference
            IInput*    input_    = nullptr;   // NOT owned by level; just a reference

            // save by pointer, no actual value
            // in that way each element (player, ball, etc... ) y onUpdate() calls the right override (because of that it was named virtual in the first place)  Ownership belongs to level.
            std::vector<std::unique_ptr<GameObject>> game_objs_;
            
            
            // dict (key-value pair) with all the paths to the player/paddle sprite asset.
            std::unordered_map<std::string, std::string> sprites_paths_;

            // Iterates all object pairs and resolves overlaps.
            void checkCollisions();
            
        public: 
        
            
            // Constructor receives renderer AND input (both not owned).
            LevelBase(std::string level_name, IRenderer* renderer, IInput* input);
            
            virtual ~LevelBase(); // destructor

            // getters
            std::string getLevelName() const;
            // Returns the path for `key`, or an empty string if the key is not registered.
            std::string getSpritePath(const std::string& key) const;

            // Accessors for the (non-owned) renderer and input.
            // Exposed so derived levels can build their entities.
            IRenderer* getRenderer() const { return renderer_; }
            IInput*    getInput()    const { return input_; }

            // setters 
            void setLevelName(std::string value);

            // Registers a single sprite path for a given entity key.
            // Overwrites the value if the key already exists.
            void addSpritePath(const std::string& key, const std::string& path);




            virtual void loadLevel(); 

            // Destroys every owned object (their dtors unsubscribe) and rebuilds
            // the level from scratch by calling loadLevel(). Mirrors how engines
            // reload a scene from its factory.
            void restartLevel();

            virtual void update(); // virtual since this will depend on the levels needs. 
            // void renderScenario(); // This method belongs to the break-out game TODO: move to scene logic

            // Registers a game object into the level.
            // Ownership is transferred to the level (via std::move).
            void addGameObject(std::unique_ptr<GameObject> obj);

        }; 


    /* end namespace definition */
}