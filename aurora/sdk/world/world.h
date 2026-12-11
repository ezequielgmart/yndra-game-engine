#pragma once
#include <string> 
#include <vector>
namespace aurora {

    class Scene;        // forward declaration (ref only)
    class GameObject;   // forward declaration — needed for the GameObject* return type
    class ResourcesManager; // forward decl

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
        void setDevMode(bool value); 
        void setDisplay(int width, int height); 
        void setAssetsRoot(const std::string& root); 
        void setLevelsRoot(const std::string& root);  
        void setResourcesManager(ResourcesManager* resources);     
        void clearDebugConsole(); 
        
        // getters       
        Scene* getLoadedScene() const;         
        bool getDebugModeOn() const;      
        bool getDevMode() const;
        std::vector<int> getDisplay() const;
        const std::string& getAssetsRoot() const;  
        const std::string& getLevelsRoot() const; 
        ResourcesManager* getResourcesManager() const;    



        GameObject* createGameObject(const std::string& name, float x = 0.0f, float y = 0.0f);
        
    private:
        World() = default;
        Scene* _scene = nullptr;
        bool debug_mode_on = false; 
        bool dev_mode = true; // TODO: change the resourcesManager the source of data if false it release 
        std::vector<int> display = {0, 0};
        std::string assets_root = "assets"; 
        std::string levels_root = "levels"; 
        ResourcesManager* _resources = nullptr;

    };

} // namespace aurora