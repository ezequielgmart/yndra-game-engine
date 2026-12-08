#include "component_base.h"

namespace aurora {

Component::Component(GameObject* owner)
    : owner_(owner) {
    // owner is expected to be non-null: GameObject::addComponent injects `this`.
}

// Default, no-op hooks. Components that need per-frame behavior override these;
// the rest keep the empty base implementation. Defining them here (not inline in
// the header) keeps the vtable anchored in exactly one translation unit.
void Component::onInit() {}

void Component::onUpdate(float dt) {}

void Component::onFixedUpdate(float fixedDt) {}

// Default: no reaction. Only components that want to react override this.
// Kept out-of-line (like onUpdate) so the vtable stays anchored in one TU.
void Component::onCollisionEnter(Component& /*other*/) {}

} // namespace aurora