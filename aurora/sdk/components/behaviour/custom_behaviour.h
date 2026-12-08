#pragma once

#include "components/component_base.h"          // Component (base class)
#include "components/transform/transform.h"     // Transform (returned by transform())
#include "game_objects/game_object.h"           // GameObject::getComponent<> (used by helpers)

#include "systems/input/IInput.h"   // NEW: full definition (we return IInput*)

namespace aurora {

/*
  CustomBehaviour
  ---------------
  Base class for USER game logic (movement, AI, mechanics, rules).

  It adds NOTHING to the update pipeline. GameObject::update already calls
  Component::onUpdate(dt) on every component, and GameObject::addComponent calls
  Component::onInit() once. So a subclass only has to override the hooks it needs:

      class BallMotor : public aura::CustomBehaviour {
      public:
          using CustomBehaviour::CustomBehaviour;   // inherit ctor(GameObject*)

          void onInit() override {
              // one-time setup; owner is already wired
          }
          void onUpdate(float dt) override {
              // per-frame logic; dt keeps it framerate-independent
              auto* t = transform();
              t->setX(t->getX() + speed_ * dt);
          }
      private:
          float speed_ = 300.0f;
      };

  Why this class exists at all (vs. deriving straight from Component):
    - It is a semantic marker: "this is gameplay code", separating engine
      components (Transform, SpriteRender, Collider) from user behavior.
    - It provides two tiny helpers so behaviors don't repeat owner/component
      boilerplate. Both are inline: this header adds NO symbols to the binary,
      which keeps the future SDK DLL ABI small and stable.
    - The helpers live HERE and not in Component on purpose: only gameplay
      needs them, and keeping Component free of Transform/GameObject deps keeps
      the engine's foundation decoupled.
*/
class CustomBehaviour : public Component {
public:
    // Inherit Component(GameObject*). The owner is injected by
    // GameObject::addComponent, so subclasses never pass it manually and only
    // override the lifecycle hooks.
    using Component::Component;

    // Alias for getOwner(): reads naturally as "my GameObject" inside gameplay.
    GameObject* gameObject() const { return getOwner(); }

    // Shortcut to the owner's Transform. Every GameObject created through
    // Scene::createGameObject gets a Transform by design, so this is expected
    // to be non-null. It returns nullptr only for manually built objects that
    // skipped Transform, matching the getComponent<T>() contract.
    Transform* transform() const {
        return getOwner()->getComponent<Transform>();
    }

    // NEW: shortcut to the input system injected by the Scene. Returns nullptr
    // if the object was built outside a Scene or input was not provided, so
    // behaviors should guard: `if (IInput* in = input()) { ... }`.
    IInput* input() const {
        return getOwner()->getInput();
    }
};

} // namespace aurora