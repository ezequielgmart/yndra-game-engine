#include "sprite_render.h"
#include <string> 

namespace aurora { 

    SpriteRender::SpriteRender(GameObject* owner)
        : Component(owner){}

    void SpriteRender::setSpritePath(std::string sprite_path) {this->sprite_path = sprite_path; }  
    void SpriteRender::setWidth(float width) {this->width = width; } 
    void SpriteRender::setHeight(float height) {this->height = height; } 
}