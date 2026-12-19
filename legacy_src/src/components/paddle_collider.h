#pragma once

#include "components/colliders/box_collider.h"

/*
    PaddleCollider
    --------------
    Marker subtype of BoxCollider. It adds NO data or behavior; its ONLY purpose
    is to give the paddle a distinct TYPE that gameplay code can recognize at a
    collision callback with dynamic_cast.

    Why a subtype instead of checking the GameObject name ("paddle-1")?
      - Type-safe: the compiler/`dynamic_cast` guarantee the kind of object.
      - Decoupled from naming: renaming the paddle in a level file does not
        silently break the ball's bounce logic.
      - Explicit: whoever reads BallMotor::onCollisionEnter sees PaddleCollider
        and immediately understands "the ball reacts differently to the paddle".

    It inherits BoxCollider's constructor (GameObject*, width, height), so in a
    Scene you create it exactly like a BoxCollider:

        go_paddle->addComponent<PaddleCollider>(paddle_width, paddle_height);
*/
class PaddleCollider : public aurora::BoxCollider {
public:
    using aurora::BoxCollider::BoxCollider;   // inherit ctor(GameObject*, float, float)
    
};