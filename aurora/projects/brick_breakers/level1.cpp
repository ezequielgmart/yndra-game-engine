
#include "level1.h"

// Concrete entities this level instantiates.
#include "player/player.h"
#include "ball/ball.h"
#include "brick/brick.h"
#include  "world.h"
#include <memory>

namespace brickbreakers {

    namespace {
        // Asset paths for this level.
        // TODO: move these out of the source and into a data/config file later.
        const std::string PLAYER_SPRITE_PATH = R"(C:\Users\jerem\Documents\yndra-game-engine\examples\breakout\assets\paddle.png)";
        const std::string BALL_SPRITE_PATH   = R"(C:\Users\jerem\Documents\yndra-game-engine\examples\breakout\assets\ball_blue_16x16.png)";
        const std::string BRICK_SPRITE_PATH  = R"(C:\Users\jerem\Documents\yndra-game-engine\examples\breakout\assets\brick_blue_mate.png)";
    }

    Level1::Level1(const std::string& level_name,
                   IRenderer* renderer,
                   aurora::IInput* input)
    : aurora::LevelBase(level_name, renderer, input){}

    Level1::~Level1() {
        if (player_died_event != kInvalidToken) {
            aurora::World::instance().unsubscribe("player_died", player_died_event);
        }
    }

    void Level1::loadLevel() {
          player_died_event = (aurora::World::instance().subscribe(
            "player_died",
            [this]() { reset_requested_ = true; }));   // only flag it here

        // 1. Register the sprite paths by key so the level can resolve them.
        addSpritePath("player", PLAYER_SPRITE_PATH);
        addSpritePath("ball",   BALL_SPRITE_PATH);
        addSpritePath("brick",  BRICK_SPRITE_PATH);

        // 2. Create the player and the ball.
        auto player = std::make_unique<aurora::Player>(getSpritePath("player"), getRenderer(), getInput());
        auto ball   = std::make_unique<aurora::Ball>(getSpritePath("ball"), getRenderer(), getInput());

        player->onInit();
        ball->onInit();

        // Attach the paddle to the ball (weak, not owned).
        ball->setPaddle(player.get());

        // 3. Build the brick grid.
        buildBrickGrid();

        // 4. Transfer ownership into the level.
        addGameObject(std::move(player));
        addGameObject(std::move(ball));
    }

    
    void Level1::update() {
        // Normal frame: onUpdate -> checkCollisions -> flush() dispatches handlers.
        aurora::LevelBase::update();

        // Consume the reset request OUTSIDE flush(); destroy + rebuild safely.
        if (reset_requested_) {
            reset_requested_ = false;
            restartLevel();
        }
    }

    void Level1::buildBrickGrid() {
        const int   brickCount            = 21;
        const float safeScreenWidthStart  = 150.0f;
        const float safeScreenWidthEnd    = 700.0f;
        const float brickWidth            = 75.0f;
        const float rowHeight             = 40.0f;

        float positionX = safeScreenWidthStart;
        float positionY = 50.0f;

        for (int i = 0; i < brickCount; ++i) {
            // Move to the next row BEFORE positioning when the width is exceeded.
            if (positionX + brickWidth > safeScreenWidthEnd) {
                positionX = safeScreenWidthStart;
                positionY += rowHeight;
            }

            auto brick = std::make_unique<aurora::Brick>(getSpritePath("brick"), getRenderer(), getInput());
            brick->setPosition(positionX, positionY);
            brick->onInit();

            addGameObject(std::move(brick));

            positionX += brickWidth;
        }
    }

    void Level1::removeAllBricks() {
        removeObjectsOfType<aurora::Brick>();
    }
    /* end namespace brickbreakers */
}