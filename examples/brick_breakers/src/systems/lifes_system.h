#pragma once

#include "components/behaviour/custom_behaviour.h"
#include "world/event_bus.h"   // EventBus::Token needs the full definition

// forward declarations so this header does NOT include ball_motor.h or game_object.h (avoids a heavier compile-time dependency and any include cycle).
namespace aurora { class GameObject; }

class BallMotor;

class LifesSystem : public aurora::CustomBehaviour {
    
    public:
        using CustomBehaviour::CustomBehaviour;
    
        ~LifesSystem() override;

        void onInit() override;
        void onUpdate(float dt) override;
        void onCollisionEnter(aurora::Component& other) override;

        /* getters/setters */
        void setLifesRemaining(int value); 
        int getLifesRemaining() const;  
        

    private:

        int lifes_remaining_ = 3; 
        aurora::EventBus::Token ball_lost_token_{0};
        bool subscribed_to_ball_lost_{false};

        /****************************************** ******** ******** ******** ******** ******** ******** ******** ******** 
         * Lazily resolves and returns the ball's BallMotor. - IMPORTANT: we CANNOT grab this in onInit(), because LifesSystem is created BEFORE the ball in main.cpp (buildTestScene order). We resolve
        it on first use instead, when the ball is guaranteed to exist.
        Returns nullptr if the ball/motor is not (yet) present.
         * 
         * ******** ******** ******** ******** ******** ******** ******** ******** ******** ******** ******** ******** 
        */
         
        BallMotor* resolveBallMotor();

        
        // Direct references, grabbed once in onInit (the C++ "SerializeField").
        // Both are non-owning: the Scene owns the GameObjects and components.
        aurora::GameObject* ball_       = nullptr;
        BallMotor*          ball_motor_ = nullptr;

};