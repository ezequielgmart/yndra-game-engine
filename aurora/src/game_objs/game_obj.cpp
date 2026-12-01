#include "game_obj.h"
#include "render/IRenderer.h"
#include "input/IInput.h"

namespace aurora { 
    
    // Initializes the base entity with its sprite path and renderer.
    GameObject::GameObject(const std::string& entity_sprite, IRenderer* renderer, IInput* input)
        : entity_sprite(entity_sprite), renderer_(renderer), input_(input) {}

    GameObject::~GameObject() = default; 

    // ---- getters ----
    float GameObject::getX() const { return x; }
    float GameObject::getY() const { return y; }
    float GameObject::getRealHeight() const { return real_height; }
    float GameObject::getRealWidth() const { return real_width; }
    float GameObject::getExpectedHeight() const { return expected_height; }
    float GameObject::getExpectedWidth() const { return expected_width; }

    // ---- setters ----
    void GameObject::setX(float value) { x = value; }
    void GameObject::setY(float value) { y = value; }

    void GameObject::setPosition(float newX, float newY) {
        setX(newX);
        setY(newY);
    }

    void GameObject::setRealWidth(float value) { real_width = value; }
    void GameObject::setRealHeight(float value) { real_height = value; }

    void GameObject::setExpectedWidth(float value) { expected_width = value; }
    void GameObject::setExpectedHeight(float value) { expected_height = value; }

    // Default implementation: nothing to do.
    // Derived classes can override to load their own state.
    void GameObject::onInit() {}

    // Default implementation: nothing to do.
    // Derived classes can override to draw/update themselves.
    void GameObject::onUpdate() {}

    // collision reaction = do nothing.
    // Only objects that care (e.g. Ball) override this.
    /*
    * Why: the hook must exist in the base class so it can be invoked from Game through a GameObject* without knowing the concrete type. The * parameters are unnamed (other) to silence "unused parameter" warnings with -Wextra (your CMakeLists.txt has it enabled).
    */
    void GameObject::onCollision(GameObject& /*other*/, Collider2D& /*otherCollider*/) {}

    void GameObject::selfDraw(){ 
        
        Rect src{ 0, 0, real_width, real_height };
        Rect dst{ x, y, expected_width, expected_height };
        renderer_->drawSprite(entityTex_, src, dst);
    }
    

}