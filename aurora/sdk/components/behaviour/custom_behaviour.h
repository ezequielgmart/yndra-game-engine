// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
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


  Why this class exists at all (vs. deriving straight from Component):
    - It is a semantic marker: "this is gameplay code", separating engine
      components (Transform, SpriteRender, Collider) from user behavior.
    - It provides two tiny helpers so behaviors don't repeat owner/component
      boilerplate. Both are inline: this header adds NO symbols to the binary,
      which keeps the future SDK DLL ABI small and stable.
    - The helpers live HERE and not in Component on purpose: only gameplay
      needs them, and keeping Component free of Transform/GameObject deps keeps
      the engine's foundation decoupled.
 
      ============================ FROZEN CONTRACT ============================
      The Python bridge (ScriptBehaviour) forwards EXACTLY these hooks and
      exposes EXACTLY these helpers. Do NOT rename or remove them.

      Hooks (inherited from Component; override only the ones you need):
        onInit()                 - once, on creation (before onEnable)
        onEnable()               - when enabled (once at start if enabled)
        onDisable()              - when disabled
        onDestroy()              - once, just before the component is released
        onUpdate(dt)             - per rendered frame
        onFixedUpdate(dt)        - per fixed physics step
        onCollisionEnter(other)  - solid collision; A first, then B
        onTriggerEnter(other)    - trigger overlap begins (no resolution)
        onTriggerExit(other)     - trigger overlap ends

      Helpers:
        gameObject()  - owning GameObject*
        transform()   - owner's Transform* (nullptr if none attached)
        input()       - IInput* (may be null; guard it)
      ========================================================================
    */
class CustomBehaviour : public Component {
public:
 
    using Component::Component;
 
    GameObject* gameObject() const { return getOwner(); }
 
    Transform* transform() const {
        return getOwner()->getComponent<Transform>();
    }
 
    IInput* input() const {
        return getOwner()->getInput();
    }
};

} // namespace aurora