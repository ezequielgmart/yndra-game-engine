// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#pragma once

#include "systems/input/IInput.h"
#include "systems/input/key.h"
#include "world/world.h"

/*
  Input (static facade)
  ---------------------
  
  Static input api 

  game code calls Input::isKeyDown(key) without ever touching the IInput
  pointer or null-checking it.

  Implementation notes:
    - Input is a NAMESPACE-LIKE class: all methods are static, the constructor
      is deleted (mirrors aurora::SceneManager).
    - It resolves the live IInput through World::instance().getInput() on each
      call. That handles the "no input system injected" case by returning false
      instead of crashing, so script code stays clean (no null guards).
    - The cost is one singleton access + one pointer reveal per key query;
      negligible compared to a frame's work, and it lets game code stay simple.

  Why not cache the pointer inside Input::isKeyDown?
    - The pointer can be injected by Runtime AFTER startup, and World is a
      singleton whose `_input` may be reassigned (e.g. tests). Querying fresh
      is correct and cheap.
*/
namespace aurora {

class Input {
public:
    // Static-only: no instances.
    Input() = delete;
    Input(const Input&) = delete;
    Input& operator=(const Input&) = delete;

    // Returns true while `key` is physically held down.
    // Returns false if the world has no input system injected (safe fail).
    static bool isKeyDown(Key key) {
        const IInput* in = World::instance().getInput();
        return in != nullptr && in->isKeyDown(key);
    }


    // actually need; extra ones cost nothing.
    static bool isKeyUp(Key key) { return !isKeyDown(key); }
};

} // namespace aurora