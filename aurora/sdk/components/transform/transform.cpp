#include "transform.h"
#include "components/registry/component_registry.h"

namespace aurora {

    Transform::Transform(GameObject* owner)
        : Component(owner) {}   // x/y initialized in-class

    void Transform::setPosition(float x, float y) { this->x = x; this->y = y; }
    void Transform::setX(float x) { this->x = x; }
    void Transform::setY(float y) { this->y = y; }
    void Transform::setRotation(float rotation) { this->rotation = rotation; }
    void Transform::setScale(float scale) { this->scale = scale; }

    // Paired getter for setPosition(): returns the current (x, y) by value.
    std::pair<float,float> Transform::getPosition() const {
        return { x, y };
    }
    
AURORA_REGISTER_COMPONENT("Transform", Transform)
}