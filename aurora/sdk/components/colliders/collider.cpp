#include "collider.h"
#include "game_objects/game_object.h"
#include "components/transform/transform.h"

namespace aurora {

Collider::Collider(GameObject* owner)
    : Component(owner) {
    // Resolve the Transform once at construction. Scene::createGameObject always
    // attaches a Transform before the caller can add other components, so this is
    // expected to succeed. If a GameObject is built manually without a Transform,
    // transform_ stays null and overlap computations must guard against it.
    if (owner != nullptr) {
        transform_ = owner->getComponent<Transform>();
    }
}

} // namespace aurora