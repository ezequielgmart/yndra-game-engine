#include "transform.h"

namespace aurora {

    Transform::Transform(GameObject* owner)
        : Component(owner) {}   // x/y initialized in-class

    void Transform::setPosition(float x, float y) { this->x = x; this->y = y; }
    void Transform::setX(float x) { this->x = x; }
    void Transform::setY(float y) { this->y = y; }
    void Transform::setRotation(float rotation) { this->rotation = rotation; }
    void Transform::setScale(float scale) { this->scale = scale; }

}