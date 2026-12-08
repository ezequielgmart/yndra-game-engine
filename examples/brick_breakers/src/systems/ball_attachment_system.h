// #pragma once 

// #include "components/behaviour/custom_behaviour.h"

// /* system to handle the integration-dependencie between ball and paddle  */

// class BallAttachmentSystem : public aurora::CustomBehaviour { 

//     public: 
        
//         // Inherit CustomBehaviour(GameObject*). The owner (levelManager) is injected
//         // by GameObject::addComponent, never passed manually.
//         using CustomBehaviour::CustomBehaviour;

//         void onInit() override;
//         void onUpdate(float dt) override;
//         void onCollisionEnter(aurora::Component& other) override;

//     private: 
    
//         bool                is_attached_ = true;
//         aurora::GameObject* paddle_      = nullptr;   //  
//         aurora::GameObject*     ball_        = nullptr;   //  

// }; 