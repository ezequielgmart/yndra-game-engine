// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#pragma once

#include "components/component_base.h"

namespace aurora {

// UIFlat: marker component defining a UI root (Unity Canvas equivalent).
// Holds the UI space size in UI units. Every RectTransform must live under
// some UIFlat ancestor; that rule is validated post-build in SceneManager
// (see SceneManager::runScene) and enforced at runtime in addComponent.
class UIFlat : public Component {
public:
    explicit UIFlat(GameObject* owner) : Component(owner) {}
    ~UIFlat() override = default;

    float getWidth() const { return width_; }
    float getHeight() const { return height_; }
    void setWidth(float w) { width_ = w; }
    void setHeight(float h) { height_ = h; }
    void setSize(float w, float h) { width_ = w; height_ = h; }

private:
    float width_{0.0f};
    float height_{0.0f};
};

} // namespace aurora