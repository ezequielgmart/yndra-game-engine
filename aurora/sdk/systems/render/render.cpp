#include "render.h"
#include "scene/scene.h"
#include "game_objects/game_object.h"
#include "components/transform/transform.h"
#include "components/render/sprite_render.h"
#include "components/colliders/box_collider.h"      // NEW
#include "components/colliders/circle_collider.h"   // NEW
#include "IRenderer.h"

namespace aurora { 

    RenderSystem::RenderSystem() = default;

    RenderSystem::~RenderSystem() = default;

    void RenderSystem::draw(Scene& scene, IRenderer& renderer) {
        // Visit every entity. Components decide what is drawn, not the type:
        // an object is renderable iff it has BOTH Transform and SpriteRender.
        scene.forEachObject([&renderer](GameObject* game_object) {
            if (!game_object) return;

            SpriteRender* sprite = game_object->getComponent<SpriteRender>();
            if (!sprite) return;              // not renderable

            Transform* transform = game_object->getComponent<Transform>();
            if (!transform) return;           // no position -> cannot draw

            const float width = sprite->getWidth();
            const float height = sprite->getHeight();

            // Convention: Transform.position is the CENTER of the entity,
            // matching BoxCollider. Convert center -> top-left for the draw rect.
            const float drawX = transform->getX() - width * 0.5f;
            const float drawY = transform->getY() - height * 0.5f;

            // loadTexture is cached by path inside the backend, so calling it
            // every frame does NOT re-decode the image. 0 means "failed".
            const TextureHandle tex = renderer.loadTexture(sprite->getSpritePath());
            if (tex == 0) return;

            // Full sprite as source region; draw it at the computed top-left.
            const Rect src{ 0.0f, 0.0f, 0.0f, 0.0f };
            const Rect dst{ drawX, drawY, width, height };

            renderer.drawSprite(tex, src, dst, 0.0f);
        });
    }

    void RenderSystem::drawColliders(Scene& scene, IRenderer& renderer) {
    scene.forEachObject([&renderer](GameObject* obj) {
        if (!obj) return;

        Transform* t = obj->getComponent<Transform>();
        if (!t) return;   // no position -> cannot draw a collider

        // A single GameObject has at most one collider. Try circle first,
        // then box. (addComponent guarantees one component per type, but a
        // game object could in theory carry either one.)
        if (auto* circle = obj->getComponent<CircleCollider>()) {
            // Center + radius. Backend draws a perimeter circle.
            renderer.drawColliderCircle(t->getX(), t->getY(),
                                        circle->getRadius());   // tint defaults to red
            return;
        }

        if (auto* box = obj->getComponent<BoxCollider>()) {
            // IMPORTANT: drawColliderRect expects CENTER (x,y) plus SIGNED
            // offsets relative to that center (left=-hw, top=-hh, right=+hw,
            // bottom=+hh). BoxCollider stores FULL width/height, so we halve.
            const float hw = box->getWidth()  * 0.5f;
            const float hh = box->getHeight() * 0.5f;

            renderer.drawColliderRect(t->getX(), t->getY(),
                                      -hw, -hh,   // left, top    (relative)
                                       hw,  hh);  // right, bottom(relative)
            return;
        }
    });
}
}