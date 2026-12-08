#include "paddle_controller.h"
#include "components/registry/component_registry.h"   // AURORA_REGISTER_COMPONENT
#include "systems/input/key.h"                        // Key::Left / Key::Right
#include "systems/input/IInput.h"                     // IInput::isKeyDown


// Out-of-line definitions matching the declarations in paddle_motor.h.
// No class body here: the full definition lives in the header so the type has
// a stable name for registration.

void PaddleController::onInit() {
    // std::printf("[TestMove] onInit -> %s\n", gameObject()->getName().c_str());
}

void PaddleController::onUpdate(float dt) {
    // 2) The input was injected by the Scene. Guard in case this object was created outside a Scene (no input -> skip movement this frame).
    aurora::IInput* in = input();
    if (!in) return;
    
    paddleMotor(dt, in); 
        

}

void PaddleController::paddleMotor(float dt, aurora::IInput* input){ 

    aurora::Transform* t = transform();   // CustomBehaviour helper; matches the variable name
    if (!t) return;              // defensive: transform() can be null

    // 3) Movement amount for THIS frame = speed(units/sec) * dt(seconds). This keeps motion identical regardless of the framerate.
    const float delta = speedPerSecond_ * dt;

    
    // 4) Compute the candidate X from the CURRENT position. We never assign the result of a setter: setters return void.

    float nextX = t->getX();

    // if (input->isKeyDown(aurora::Key::Left))  nextX -= delta;
    if (input->isKeyDown(aurora::Key::Left))  nextX -= delta;
    if (input->isKeyDown(aurora::Key::Right)) nextX += delta;

    // 5) Clamp to the playfield BEFORE writing. TODO: replace 652.0f with the
    //    real right bound (screen width - half paddle width, etc.).
    const float kMinX = 75.0f;
    const float kMaxX = 710.0f;

    if (nextX < kMinX) nextX = kMinX;
    if (nextX > kMaxX) nextX = kMaxX;

    
    t->setPosition(nextX, t->getY());   // setPosition returns void → call it, don't assign
}




// needs to include this .cpp or know the concrete type.
AURORA_REGISTER_COMPONENT("PaddleController", PaddleController)