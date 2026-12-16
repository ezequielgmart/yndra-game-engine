#pragma once

#include "components/behaviour/custom_behaviour.h"
#include "world/event_bus.h"   // EventBus::Token needs the full definition

class BrickHealthSystem : public aurora::CustomBehaviour {
    
    public:
    
        using CustomBehaviour::CustomBehaviour;
    
        ~BrickHealthSystem() override;

        void onInit() override;
        void onUpdate(float dt) override;
        void onCollisionEnter(aurora::Component& other) override;

        /* getters/setters */
        void setHealthRemaining(int value); 
        int getHealthRemaining() const;  

        void setHitPoints(int value);
        int getHitPoints() const; 
        
        void setBrickWasHit(bool value);
        bool getBrickWasHit() const;  

        
        // True ONCE after health reaches 0. Clears the flag. Safe to call from the
        // game loop (never from inside a publish() handler).
        bool consumeDestroyRequest();

    private:

        int hit_points_ = 1; 
        bool brick_was_hit_    = false;
        bool pending_destroy_  = false;   // NEW: edge flag, consumed OUTSIDE dispatch
        aurora::EventBus::Token brick_was_hit_token_{0};
        bool subscribed_brick_was_hit_{false};

};