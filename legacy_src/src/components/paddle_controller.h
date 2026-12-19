#pragma once
// #include "input/IInput.h"
#include "components/behaviour/custom_behaviour.h"

/*
  PaddleController
  --------
  

  Declared in a header (not directly inside a .cpp) so the type has a stable
  name and can be registered with AURORA_REGISTER_COMPONENT in paddle_motor.cpp.
*/
namespace aurora { class IInput; }

class PaddleController : public aurora::CustomBehaviour {
  public:
      // Inherit CustomBehaviour(GameObject*). The owner is injected by
      // GameObject::addComponent, so subclasses never pass it manually.
      using CustomBehaviour::CustomBehaviour;

      void onInit() override;
      void onUpdate(float dt) override;

      void paddleMotor(float dt, aurora::IInput* input); 
      // void paddleShooting(float dt, aurora::IInput* input);

      
  private:
      //  paddle movement speed in UNITS PER SECOND (framerate-independent).
      float speedPerSecond_ = 500.0f;
};
