#pragma once

/*
  Event payloads shared by publishers and subscribers.

  WHY A SHARED HEADER:
    EventBus keys handlers by std::type_index(typeid(T)). If each .cpp declares
    its own local `struct BrickHitEvent`, dispatch only works while both copies
    are byte-identical AND share the same unqualified name (same mangling). Add
    a field to one copy, or wrap one in a namespace, and the subscriber silently
    stops receiving. One definition, included by everyone, removes that risk.

  RULE: one event = one struct here. No logic, no methods, no includes needed.
*/
namespace brick_breakers {

    // Published by BallMotor when the ball leaves the playfield.
    struct BallLostEvent {
        // Life count the publisher knows about (0 if unknown). LivesSystem is
        // the owner of the authoritative counter and may ignore this value.
        int remainingLives;
    };

    // Published by BrickCollider when a BALL touches a brick.
    // Intentionally EMPTY: the brick's health state lives in BrickHealthSystem
    // (same GameObject), so the publisher and subscriber stay decoupled.
    struct BrickHitEvent { 
              // Identity of the brick that was hit. The bus broadcasts to EVERY
        // subscriber, so each one must check whether the event is for it.
        
        aurora::GameObject* brick = nullptr;   // non-owning; Scene owns it
    };

    
    struct PlayerDiedEvent { };
    
    struct GameOver {}; 
}