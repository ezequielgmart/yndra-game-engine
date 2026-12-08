// #include "ball_attachment_system.h"
// #include "world/world.h"
// #include "world/event_bus.h"
// #include "scene/scene.h"
// #include <cstdio>
// #include "game_objects/game_object.h"

// // components
// #include "components/transform/transform.h"
// #include "components/registry/component_registry.h"
// #include "components/body2d/body2d.h"              // Body2D (concrete type -> getComponent works)

// // custom components 
// #include "src/components/paddle_collider.h"       

// // engine systems
// #include "systems/input/key.h"  
// #include "systems/input/IInput.h"   

// // internal libs
// #include <cmath>   // std::sin, std::cos

//     void BallAttachmentSystem::onInit() {

//         aurora::Scene* scene = aurora::World::instance().getLoadedScene();

//         if (!scene) return;

//         ball_ = scene->findByName("ball-1");  
//         paddle_ = scene->findByName("paddle-1");  
            
//         // Cache the ball's own Body2D (concrete type -> getComponent returns it).
//         // Guard every use: a ball without Body2D simply will not be physics-driven.
//         ball_body_ = ball_->getComponent<aurora::Body2D>();

//         // Start attached: Body2D must NOT move the ball yet. BallMotor owns the X while we follow the paddle. This is the "single writer" rule in action.
//         if (body_) {
//             body_->setIsKinematic(true);
//             body_->setVelocity(0.0f, 0.0f);
//         }
//     }

//     void BallAttachmentSystem::onUpdate(float dt) {  }

//     void BallAttachmentSystem::onCollisionEnter(aurora::Component& other) { }

    
// AURORA_REGISTER_COMPONENT("BallAttachmentSystem", BallAttachmentSystem)