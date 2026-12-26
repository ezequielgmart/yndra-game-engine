#include "text_render.h"
#include "components/registry/component_registry.h"
#include "components/transform/rect_transform.h" 
#include "game_objects/game_object.h" 
#include <cstdio> 

namespace aurora {

    TextRenderer::TextRenderer(GameObject* owner)
        : Component(owner) {}

        
    void TextRenderer::onInit() {
        // TextRenderer draws inside a UI rect, so its owner should carry a
        // RectTransform. Non-blocking: report and keep going so a level
        // still loads; render.cpp falls back to the raw Transform position.
        if (getOwner() && getOwner()->getComponent<RectTransform>() == nullptr) {
            std::fprintf(stderr,
                "[TextRenderer] '%s' needs a RectTransform (found no RectTransform). "
                "Text will render at the node's raw Transform position.\n",
                getOwner()->getName().c_str());
        }
    }


    AURORA_REGISTER_COMPONENT("TextRenderer", TextRenderer);

}