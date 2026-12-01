#include "level/level_base.h"
#include "render/IRenderer.h"
#include "collider/collider_base.h" 
#include "collider/circle_collider.h"
#include "collider/collider.h" 
#include "world.h"
#include <vector>
#include <iostream>
#include <memory>


namespace aurora { 

    LevelBase::LevelBase(std::string level_name, IRenderer* renderer, IInput* input)
        : level_name(level_name), renderer_(renderer), input_(input) {} 

    LevelBase::~LevelBase() = default; // destructor

            
    // setters 
    void LevelBase::setLevelName(std::string value) { level_name = value; };

    // getters
    std::string LevelBase::getLevelName() const { return level_name; }; 


    /*
        // register
        addSpritePath("player", PLAYER_SPRITE_PATH / path);
        addSpritePath("ball",   BALL_SPRITE_PATH);
        addSpritePath("brick",  BRICK_SPRITE_PATH);

        // access within the loadLevel()
        auto player = std::make_unique<Player>(getSpritePath("player"), renderer_, input_);
    */
    void LevelBase::addSpritePath(const std::string& key, const std::string& path) {
        sprites_paths_[key] = path;
    }

    std::string LevelBase::getSpritePath(const std::string& key) const {
        const auto it = sprites_paths_.find(key);
        return (it != sprites_paths_.end()) ? it->second : std::string();
    }



    void LevelBase::checkCollisions() {
        // --- Collision Detection & Resolution ---
        // 
        // Global Idea: Compare each object against every subsequent object. 
        // If two colliders overlap, notify both objects so they can react.
        //
        // 1. Outer Loop: Iterate through all game objects using std::size_t 
        //    to avoid signed/unsigned comparison warnings (-Wsign-compare with -Wextra).
        for (std::size_t i = 0; i < game_objs_.size(); ++i) {
            Collider2D* a = game_objs_[i]->getCollider();
            
            // Skip objects without a collider (uninitialized or non-colliding entities).
            if (a == nullptr) continue;

            // 2. Inner Loop (Triangular/Pairwise pattern in O(n²)):
            //    Start at i + 1 to avoid self-comparison (i, i) and duplicate pairs (i, j vs j, i).
            //    For 3 objects (A, B, C), this checks: (A,B), (A,C), and (B,C) uniquely.
            for (std::size_t j = i + 1; j < game_objs_.size(); ++j) {
                Collider2D* b = game_objs_[j]->getCollider();
                if (b == nullptr) continue;

                // 3. Overlap Check: Uses double-dispatch to handle box-box, circle-circle, 
                //    and circle-box collisions polymorphically without knowing concrete types.
                if (!a->overlaps(*b)) continue;

                // 4. Notification: Notify BOTH objects independently (Open/Closed Principle).
                //    Passing dereferenced objects and colliders (*game_objs_[j], *b) allows 
                //    each entity to handle its own collision logic (e.g., Ball bounces off Player, 
                //    Brick breaks and awards points, while Player does nothing).
                game_objs_[i]->onCollision(*game_objs_[j], *b);
                game_objs_[j]->onCollision(*game_objs_[i], *a);
            }
        }
    }
         
    // update method: defined at namespace scope 
    void LevelBase::update() {
        if (!renderer_) return;

        renderer_->beginFrame();              // 1. open frame
        renderer_->clear({30, 30, 40, 255});  // 2. background

        for (auto& obj : game_objs_) {        // 3. each entity draws itself
            obj->onUpdate();
        }

        checkCollisions();               // 2. detect overlaps after moving and resolved before flushing
    
        // Phase 3: dispatch everything that was enqueued this frame (FIFO).
        // Events published *inside* a handler go to the next frame's flush.
        World::instance().flush();

        renderer_->endFrame();                // 4. present frame
    } 

    void LevelBase::loadLevel() {}
    void LevelBase::addGameObject(std::unique_ptr<GameObject> obj) {
        if (obj) game_objs_.push_back(std::move(obj));
    }
    
    void LevelBase::restartLevel() {
        // Each unique_ptr destructor runs now. Entities that subscribed to the
        // event bus must unsubscribe in their own destructors (RAII).
        game_objs_.clear();

        // Rebuild the level from scratch (calls the derived loadLevel()).
        loadLevel();
    }

}