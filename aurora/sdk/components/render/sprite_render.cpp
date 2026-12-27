// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "sprite_render.h"
#include "components/registry/component_registry.h"
#include <string> 

namespace aurora { 

    SpriteRender::SpriteRender(GameObject* owner)
        : Component(owner){}


    void SpriteRender::setWidth(float value)  { this->width_  = value; }
    void SpriteRender::setHeight(float value) { this->height_ = value; }
    
AURORA_REGISTER_COMPONENT("SpriteRender", SpriteRender);
}