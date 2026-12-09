#pragma once
#include <string> 
#include <vector>
namespace aurora {

    class Scene;        // forward declaration (ref only)
    class GameObject;   // forward declaration — needed for the GameObject* return type

    class World {
    public:
        static World& instance() {
            static World w;
            return w;
        }

        World(const World&)            = delete;
        World& operator=(const World&) = delete;
        World(World&&)                 = delete;
        World& operator=(World&&)      = delete;

        ~World() = default;

        // setters
        void   loadScene(Scene& scene);  
        void setDebugModeOn(bool value); 
        void setDisplay(int width, int height); 
        void clearDebugConsole(); 
        
        // getters       
        Scene* getLoadedScene() const;         
        bool getDebugModeOn() const;
        std::vector<int> getDisplay() const;



        GameObject* createGameObject(const std::string& name, float x = 0.0f, float y = 0.0f);
        
    private:
        World() = default;
        Scene* _scene = nullptr;
        bool debug_mode_on = false; 
         std::vector<int> display = {0, 0};
    };

} // namespace aurora