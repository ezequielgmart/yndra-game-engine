#include "brick_factory.h"

#include "game_objects/game_object.h"
#include "world/world.h"
#include "components/render/sprite_render.h"
#include "brick_collider.h"     // CHANGED: brick-specific collider (was PaddleCollider)
#include <string>

namespace brickBreakers {

    aurora::GameObject* createBrick(float x, float y) {
        static const std::string spritePath =
            R"(C:\Users\jerem\Documents\yndra-game-engine\examples\brick_breakers\assets\block_blue.png)";

        auto* go = aurora::World::instance().createGameObject("brick", x, y);
        if (!go) return nullptr;

        auto* sprite = go->addComponent<aurora::SpriteRender>();
        sprite->setSpritePath(spritePath);
        sprite->setWidth(kBrickWidth);
        sprite->setHeight(kBrickHeight);

        // CHANGED: the brick's own collider. It publishes BrickHitEvent when a
        // ball touches it. Same box geometry as before.
        go->addComponent<BrickCollider>(kBrickWidth, kBrickHeight);

        // NEW: subscriber on the SAME GameObject, created by name through the
        // ComponentRegistry. Avoids including the system's header here.
        go->addComponent("BrickHealthSystem");

        return go;
    }
}