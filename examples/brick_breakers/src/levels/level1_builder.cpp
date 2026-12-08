
#include "level1_builder.h"

#include "scene/scene.h"
// ... other includes you need (sprites, colliders, body2d, components) ...

// ------ components ---------------------
#include "components/registry/component_registry.h"
#include "components/render/sprite_render.h"
#include "components/colliders/box_collider.h"
#include "components/colliders/circle_collider.h"
#include "components/body2d/body2d.h"

// custom colliders
#include "src/components/paddle_collider.h"   // PaddleCollider marker

// ---- libs --------------------------
#include <filesystem>
#include <iostream>
#include <string> 


static void buildTopWallGameObj(aurora::Scene& scene){


    float initial_x = 395.0f;
    float initial_y = 0.0f;
    float width = 805.0f;
    float height = 1.0f;

    auto* go = scene.createGameObject("wall-1", initial_x, initial_y);  //  

    // Physics footprint: same size, centered on the Transform by convention.
    go->addComponent<aurora::BoxCollider>(width, height);

    // Created BY NAME via the ComponentRegistry: no need to include the
    // component's header/.cpp here. The type self-registers inside
    // motor.cpp. Returns Component* (nullptr if the name is unknown).
    // go_paddle->addComponent("PaddleController");   // TEMPORARY dt/onInit verification
}

static void buildLeftWallGameObj(aurora::Scene& scene){

    float initial_x = 0.0f;
    float initial_y = 100.0f;
    float width = 1.0f;
    float height = 1000.0f;

    auto* go = scene.createGameObject("wall-2", initial_x, initial_y);  //  

    // Physics footprint: same size, centered on the Transform by convention.
    go->addComponent<aurora::BoxCollider>(width, height);

    // Created BY NAME via the ComponentRegistry: no need to include the
    // component's header/.cpp here. The type self-registers inside
    // motor.cpp. Returns Component* (nullptr if the name is unknown).
    // go_paddle->addComponent("PaddleController");   // TEMPORARY dt/onInit verification
}


static void buildRightWallGameObj(aurora::Scene& scene){

    float initial_x = 800.0f;
    float initial_y = 100.0f;
    float width = 1.0f;
    float height = 1000.0f;
    

    auto* go = scene.createGameObject("wall-3", initial_x, initial_y);  //  

    // Physics footprint: same size, centered on the Transform by convention.
    go->addComponent<aurora::BoxCollider>(width, height);

    // Created BY NAME via the ComponentRegistry: no need to include the
    // component's header/.cpp here. The type self-registers inside
    // motor.cpp. Returns Component* (nullptr if the name is unknown).
    // go_paddle->addComponent("PaddleController");   // TEMPORARY dt/onInit verification
}

static void buildLevelManager(aurora::Scene& scene){


    auto* go = scene.createGameObject("level_manager-1", -100, -100);  //  

    // Physics footprint: same size, centered on the Transform by convention.


    // Created BY NAME via the ComponentRegistry: no need to include the
    // component's header/.cpp here. The type self-registers inside
    // motor.cpp. Returns Component* (nullptr if the name is unknown).
    go->addComponent("Level1Manager");   // TEMPORARY dt/onInit verification
    go->addComponent("LifesSystem");    
}


static void buildPaddleGameObj(aurora::Scene& scene){
    std::string SPRITE = R"(C:\Users\jerem\Documents\yndra-game-engine\examples\brick_breakers\assets\paddle_white_125x25.png)";

    float paddle_initial_x = 400.0f;
    float paddle_initial_y = 550.0f;
    float paddle_width = 125.0f;
    float paddle_height = 15.0f;

    auto* go_paddle = scene.createGameObject("paddle-1", paddle_initial_x, paddle_initial_y);  //  

    // Appearance: sprite path + draw size (FULL size, not half-extents).
    auto* sprite = go_paddle->addComponent<aurora::SpriteRender>();
    sprite->setSpritePath(SPRITE);
    sprite->setWidth(paddle_width);
    sprite->setHeight(paddle_height);

    
    // Physics footprint: use PaddleCollider (a BoxCollider subtype) instead of
    // the plain BoxCollider. Same geometry, but distinct TYPE so BallMotor can
    // recognize the paddle in collision callbacks and steer the ball by hit point.
    go_paddle->addComponent<PaddleCollider>(paddle_width, paddle_height);

    // Created BY NAME via the ComponentRegistry: no need to include the
    // component's header/.cpp here. The type self-registers inside
    // paddle_motor.cpp. Returns Component* (nullptr if the name is unknown).
    go_paddle->addComponent("PaddleController");   // TEMPORARY dt/onInit verification
}

/* TODO: this methods is just a place holder, I expected to change this approach when I start to use the json files to declare the game-objs - levels */

static void buildBallGameObj(aurora::Scene& scene){ 
    std::string SPRITE = R"(C:\Users\jerem\Documents\yndra-game-engine\examples\brick_breakers\assets\ball_blue_16x16.png)";

    float initial_x = 400.0f;
    float initial_y = 540.0f;
    float width = 16.0f;
    float height = 16.0f;
    float diameter = 16.0f;
    float ballRadius = diameter * 0.5f;   


    auto* go = scene.createGameObject("ball-1", initial_x, initial_y);  //  

    // Appearance: sprite path + draw size (FULL size, not half-extents).
    auto* sprite = go->addComponent<aurora::SpriteRender>();
    sprite->setSpritePath(SPRITE);
    sprite->setWidth(width);
    sprite->setHeight(height);


    // Physics footprint: same size, centered on the Transform by convention.
    go->addComponent<aurora::CircleCollider>(ballRadius);

    /*
        the ball starts ATTACHED. Its Body2D is created kinematic (n integration) and with zero velocity. BallMotor will switch it to dynamic and set the launch velocity when the player presses Up. We no longer bak a starting velocity here: the speed belongs to the "shoot" action.
    
    */

    auto* body = go->addComponent<aurora::Body2D>();
    body->setIsKinematic(true);
    body->setVelocity(0.0f, 0.0f);

    go->addComponent("BallMotor");   

}



namespace brick_breakers {
    // TODO - move this to json files
    // Builds the scene using the new GameObject + Component model.
    void buildLevel1(aurora::Scene& scene) {
            buildLevelManager(scene);
            buildTopWallGameObj(scene);
            buildLeftWallGameObj(scene);
            buildRightWallGameObj(scene);
            buildPaddleGameObj(scene); 
            buildBallGameObj(scene); 
    }

}