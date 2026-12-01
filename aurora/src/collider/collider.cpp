
#include "game_objs/game_obj.h"
#include "render/IRenderer.h"
#include "collider.h"
#include "circle_collider.h"

namespace aurora { 

    // Initialization order must match the declaration order in the header
    // to avoid -Wreorder warnings.
    Box2DCollider::Box2DCollider(GameObject& owner,
                                 float x, float y,
                                 float left, float top, float right, float bottom,
                                 IRenderer* renderer)
    : owner_(owner),
          left(left), top(top), right(right), bottom(bottom),
          x(x), y(y),
          renderer_(renderer) {}
        
    Box2DCollider::~Box2DCollider() = default; 


    // ---- getters ----
    float Box2DCollider::getX() const { return x; }
    float Box2DCollider::getY() const { return y; }
    float Box2DCollider::getLeft() const { return left; }
    float Box2DCollider::getTop() const { return top; }
    float Box2DCollider::getRight() const { return right; }
    float Box2DCollider::getBottom() const { return bottom; }

    // ---- setters ----
    void Box2DCollider::setX(float value) { x = value; }
    void Box2DCollider::setY(float value) { y = value; }
    void Box2DCollider::setPosition(float newX, float newY) {
        setX(newX);
        setY(newY);
    }

    // Draws the collider's red debug rectangle.
    // No-op when renderer_ is null. Intended to be called from the render
    // phase, never from update().
    void Box2DCollider::render() const {
        if (renderer_ == nullptr) {
            return;
        }

        // drawColliderRect expects the position plus the raw box extents;
        // the backend combines them into a screen-space rectangle.
        renderer_->drawColliderRect(x, y, left, top, right, bottom);
    }

    // Dispatches the overlap test to the correct typed overload.
    // Because `other` is only known as the base Collider2D reference, we cannot
    // run the geometry here. Instead each concrete collider implements the
    // reverse call (double dispatch): we ask `other` "do you overlap this box?".
    // The answer will be resolved by the other collider's actual dynamic type.
    bool Box2DCollider::overlaps(const Collider2D& other) const {
        return other.overlapsBox(*this);
    }
    
    // Axis-Aligned Bounding Box (AABB) vs AABB intersection test.
    // Assumes `x, y` is the box CENTER and `left, top, right, bottom` are the
    // extents RELATIVE to that center (e.g. left = -hw, right = +hw).
    bool Box2DCollider::overlapsBox(const Box2DCollider& other) const {
        // Compute this box's absolute min/max bounds on each axis.
        //   aMinX = left-most edge, aMaxX = right-most edge
        //   aMinY = top-most  edge, aMaxY = bottom-most edge
        float aMinX = x + left,  aMaxX = x + right;
        float aMinY = y + top,   aMaxY = y + bottom;

        // Compute the other box's absolute min/max bounds in the same way,
        // reading its position and extents through the public getters.
        float bMinX = other.getX() + other.getLeft(), bMaxX = other.getX() + other.getRight();
        float bMinY = other.getY() + other.getTop(),  bMaxY = other.getY() + other.getBottom();

        // Two AABB boxes overlap only if their intervals overlap on BOTH axes.
        //   - aMinX < bMaxX  -> this box starts before the other ends (X)
        //   - aMaxX > bMinX  -> this box ends after the other starts (X)
        //   - aMinY < bMaxY  -> this box starts before the other ends (Y)
        //   - aMaxY > bMinY  -> this box ends after the other starts (Y)
        // If any separation exists on either axis, the boxes do NOT overlap.
        // Note: touching edges (aMinX == bMaxX) count as NOT overlapping.
        return aMinX < bMaxX && aMaxX > bMinX &&
            aMinY < bMaxY && aMaxY > bMinY;
    }

    bool Box2DCollider::overlapsCircle(const CircleCollider& other) const {
        return other.overlapsBox(*this);  // reuse the circle-vs-box math
    }
}