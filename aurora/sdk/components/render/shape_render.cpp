// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "shape_render.h"
#include "components/registry/component_registry.h"

namespace aurora {

ShapeRender::ShapeRender(GameObject* owner)
    : Component(owner) {}

AURORA_REGISTER_COMPONENT("ShapeRender", ShapeRender)

} // namespace aurora