#pragma once

#include "components/behaviour/custom_behaviour.h"

// Forward-declare aurora::GameObject (only storing a pointer here).
// BallMotor lives in the global namespace, so every use below MUST be `aurora::GameObject`.
namespace aurora { class GameObject; class Body2D; class Component; }

class BallMotor : public aurora::CustomBehaviour {
    
    public:
        using CustomBehaviour::CustomBehaviour;

        // Non-owning handle to the paddle. Scene owns the actual object.
        void                setPaddle(aurora::GameObject* obj) { paddle_ = obj; }
        aurora::GameObject* getPaddle() const                  { return paddle_; }

        void onInit() override;
        void onUpdate(float dt) override;

        // class already implements the full collision contract.
        void onCollisionEnter(aurora::Component& other) override;

        void shootBall(float dt, aurora::IInput* input); 

        void setIsOutOfBouds(bool value); 

        bool getIsOutOfBouds() const; 
                
        void resetToAttached();
        
    private:

        bool is_attached_ = true;
        bool is_out_of_bouds = false; 

        
        // Launch velocity (units/second, Y-down => negative Y is up). Applied
        // ONCE when the player shoots; afterwards physics owns the velocity.
        float               launchVelX_ = 300.0f;
        float               launchVelY_ = -420.0f;

        aurora::GameObject* paddle_      = nullptr;   // non-owning
        aurora::Body2D*     body_        = nullptr;   // non-owning, cached in onInit
};