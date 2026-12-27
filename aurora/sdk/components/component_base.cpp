
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "component_base.h"
#include "components/registry/component_registry.h" 
#include <typeinfo>   

namespace aurora {

Component::Component(GameObject* owner)
    : owner_(owner) {
    // owner is expected to be non-null: GameObject::addComponent injects `this`.
}
 
void Component::onInit() {}

void Component::onDestroy() {}
void Component::onEnable() {}
void Component::onDisable() {}
void Component::onUpdate(float dt) {}
void Component::onFixedUpdate(float fixedDt) {}
void Component::onCollisionEnter(Component& /*other*/) {}   
void Component::onTriggerEnter(Component& /*other*/) {}
void Component::onTriggerExit(Component& /*other*/) {}


std::string Component::getTypeName() const {
    // Dynamic type of THIS object (not the static Component type), so a
    // PaddleCollider reports "PaddleCollider", not "BoxCollider".
    const std::string* name =
        ComponentRegistry::instance().getTypeName(typeid(*this));
    return name ? *name : std::string("Component");
}

void Component::setEnabled(bool value) {
    if (enabled_ == value) return;   // no change -> no hook
    enabled_ = value;
    if (enabled_) onEnable();
    else          onDisable();
}

} // namespace aurora