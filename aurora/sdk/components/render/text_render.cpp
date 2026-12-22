#include "text_render.h"
#include "components/registry/component_registry.h"

namespace aurora {

    TextRenderer::TextRenderer(GameObject* owner)
        : Component(owner) {}

    AURORA_REGISTER_COMPONENT("TextRenderer", TextRenderer);

}