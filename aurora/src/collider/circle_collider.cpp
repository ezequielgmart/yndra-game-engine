
#include "game_objs/game_obj.h"
#include "render/IRenderer.h" 
#include "collider_base.h"  
#include "collider.h"   // 
#include "circle_collider.h"  

namespace aurora { 

    // Initialization order must match the declaration order in the header
    // to avoid -Wreorder warnings.
    CircleCollider::CircleCollider(GameObject& owner,
                                   float x, float y,
                                   float radius,
                                   IRenderer* renderer)
    : owner_(owner),
          x(x), y(y),
          radius(radius),
          renderer_(renderer) {}
        
    CircleCollider::~CircleCollider() = default; 


    // ---- getters ----
    float CircleCollider::getX() const { return x; }
    float CircleCollider::getY() const { return y; }
    float CircleCollider::getRadius() const { return radius; }

    // ---- setters ----
    void CircleCollider::setX(float value) { x = value; }
    void CircleCollider::setY(float value) { y = value; }
    void CircleCollider::setPosition(float newX, float newY) {
        setX(newX);
        setY(newY);
    }
    void CircleCollider::setRadius(float value) { radius = value; }

    // Draws the collider's red debug circle.
    // No-op when renderer_ is null. Intended to be called from the render
    // phase, never from update().
    void CircleCollider::render() const {
        if (renderer_ == nullptr) {
            return;
        }

        // drawColliderCircle expects the center plus the radius; the backend
        // builds the screen-space circle from these values.
        renderer_->drawColliderCircle(x, y, radius);
    }
    
    // Double dispatch: ask the other collider to run the test with us.
bool CircleCollider::overlaps(const Collider2D& other) const {
    return other.overlapsCircle(*this);
}

// Circle vs Circle: overlap when the distance between centers is
// strictly less than the sum of both radii.
bool CircleCollider::overlapsCircle(const CircleCollider& other) const {
    float dx = x - other.getX();
    float dy = y - other.getY();
    float rSum = radius + other.getRadius();
    return (dx * dx + dy * dy) < (rSum * rSum);  // compare squared, avoid sqrt
}

// Circle vs Box: find the closest point on the box to the circle center,
// then check if the distance to that point is within the radius.
bool CircleCollider::overlapsBox(const Box2DCollider& other) const {
    // Absolute box bounds (center + relative extents).
    float bMinX = other.getX() + other.getLeft();
    float bMaxX = other.getX() + other.getRight();
    float bMinY = other.getY() + other.getTop();
    float bMaxY = other.getY() + other.getBottom();

    // Clamp the circle center to the box to get the nearest point.
    float closestX = (x < bMinX) ? bMinX : (x > bMaxX ? bMaxX : x);
    float closestY = (y < bMinY) ? bMinY : (y > bMaxY ? bMaxY : y);

    // Distance from the circle center to that closest point.
    float dx = x - closestX;
    float dy = y - closestY;
    return (dx * dx + dy * dy) < (radius * radius);
}

// -- end namespace aurora
}
