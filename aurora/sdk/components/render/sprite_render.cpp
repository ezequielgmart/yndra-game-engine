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