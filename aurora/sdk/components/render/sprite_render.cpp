#include "sprite_render.h"
#include "components/registry/component_registry.h"
#include <string> 

namespace aurora { 

    SpriteRender::SpriteRender(GameObject* owner)
        : Component(owner){}

    void SpriteRender::setSpritePath(std::string sprite_path) {this->sprite_path = sprite_path; }  
    void SpriteRender::setWidth(float width) {this->width = width; } 
    void SpriteRender::setHeight(float height) {this->height = height; } 

    
AURORA_REGISTER_COMPONENT("SpriteRender", SpriteRender);
}