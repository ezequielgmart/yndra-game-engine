// here will be the main gameloop. 

#include "gameloop/game_engine.h"
#include "render/IRenderer.h"
#include "collider/collider.h" 
#include <iostream>
#include <memory>


namespace aurora { 

    // namespace {
    //     // TODO: Change the src paths for these assets 
    //     // Keep asset paths out of the constructor body.
    //     const std::string PLAYER_SPRITE_PATH = R"(C:\Users\jerem\Documents\yndra-game-engine\examples\breakout\assets\paddle.png)";
        
    //     const std::string BALL_SPRITE_PATH = R"(C:\Users\jerem\Documents\yndra-game-engine\examples\breakout\assets\ball_blue_16x16.png)";

    //     const std::string BRICK_SPRITE_PATH = R"(C:\Users\jerem\Documents\yndra-game-engine\examples\breakout\assets\brick_blue_mate.png)";
    // }


    // Store both pointers in the member initializer list.
    GameEngine::GameEngine(int height, int width, IRenderer* renderer, IInput* input)
        : height_(height), width_(width), renderer_(renderer), input_(input) {}

    GameEngine::~GameEngine() = default; // destructor by default

    int GameEngine::getHeight() const { return height_; };
    int GameEngine::getWidth() const { return width_; };

    void GameEngine::runEngine() {

        if (!renderer_ || !input_) return;   // both are required

        // ---- load entities (once) ----
        // Create the player as a unique_ptr so it lives in game_objs_ (owned by Game).
        // Polymorphic storage: the object is kept as GameObject but its Player
        // overrides (onInit/onUpdate) are still called through the virtual methods.
        // onInit() loads the sprite and sets the starting state exactly once here.
        // auto player = std::make_unique<Player>(PLAYER_SPRITE_PATH, renderer_, input_);
        
        // auto ball = std::make_unique<Ball>(BALL_SPRITE_PATH, renderer_, input_);


        // renderScenario(); 

        // player->onInit();
        // ball->onInit();

        // attach  the paddle to the ball. 
        // ball->setPaddle(player.get());

        // Move transfers ownership into the vector; the local unique_ptr becomes empty,
        // so it no longer destructs the player at the end of this scope.
        // game_objs_.push_back(std::move(player));
        // game_objs_.push_back(std::move(ball));
        
        
        bool running = true; 

        while (running) {
            running = renderer_->pumpEvents(*input_); // single pump, forwards to input
            // update();

        }
    }



    void GameEngine::checkCollisions() {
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
    // void Game::update() {
    //     if (!renderer_) return;

    //     renderer_->beginFrame();              // 1. open frame
    //     renderer_->clear({30, 30, 40, 255});  // 2. background

    //     for (auto& obj : game_objs_) {        // 3. each entity draws itself
    //         obj->onUpdate();
    //     }

    //     checkCollisions();               // 2. detect overlaps after moving

    //     renderer_->endFrame();                // 4. present frame
    // } 


    // void Game::renderScenario(){
    //     int bricks = 21;
    //     float safeScreenWidthStart = 150.0f;
    //     float safeScreenWidthEnd   = 700.0f;
    //     float width = 75.0f;
    //     // float gap   = 10.0f;
    //     float positionX = safeScreenWidthStart;
    //     float positionY = 50.0f;

    //     for (int i = 0; i < bricks; ++i){
    //         auto brick = std::make_unique<Brick>(BRICK_SPRITE_PATH, renderer_, input_);

    //         // salto de fila ANTES de posicionar, contando el ancho real
    //         if (positionX + width > safeScreenWidthEnd){
    //             positionX = safeScreenWidthStart;
    //             positionY += 40.0f;
    //         }

    //         brick->setPosition(positionX, positionY);  // Always
    //         brick->onInit();
    //         game_objs_.push_back(std::move(brick));

    //         positionX += width;
    //     }
    // }
    // closes namespace aurora
}       