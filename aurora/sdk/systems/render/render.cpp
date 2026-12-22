#include "render.h"
#include "scene/scene.h"
#include "game_objects/game_object.h"
#include "components/transform/transform.h"
#include "components/render/sprite_render.h"
#include "components/colliders/box_collider.h"      
#include "components/colliders/circle_collider.h"   
#include "components/render/text_render.h"    
#include "IRenderer.h"
#include "data/resource_manager.h" 

namespace aurora { 

    RenderSystem::RenderSystem() = default;

    RenderSystem::~RenderSystem() = default;

    void RenderSystem::draw(Scene* scene, IRenderer& renderer, ResourcesManager& resources) {
        scene->forEachObject([&renderer, &resources](GameObject* game_object) {
            if (!game_object) return;

            // A GameObject needs a Transform to be drawable at all. Everything
            // below (sprite and text alike) draws in screen coordinates derived
            // from the Transform's center. Skipping early avoids re-fetching
            // Transform twice when the object has both render components.
            Transform* transform = game_object->getComponent<Transform>();
            if (!transform) return;

            // ------------------------------------------------------------------
            // SPRITE (drawn first so that a TextRenderer on the same GameObject
            //         renders on top — rare but supported)
            // ------------------------------------------------------------------
            if (SpriteRender* sprite = game_object->getComponent<SpriteRender>()) {
                const float width = sprite->getWidth();
                const float height = sprite->getHeight();

                const float drawX = transform->getX() - width * 0.5f;
                const float drawY = transform->getY() - height * 0.5f;

                // The RESOURCE MANAGER resolves the texture (disk in dev mode,
                // packed .data in release) and caches it by logical key. The
                // renderer only draws the resulting handle. 0 means "failed".
                const TextureHandle tex = resources.loadTexture(sprite->getSpritePath());
                if (tex != 0) {
                    const Rect src{ 0.0f, 0.0f, 0.0f, 0.0f };
                    const Rect dst{ drawX, drawY, width, height };
                    renderer.drawSprite(tex, src, dst, 0.0f);
                }
            }

            // ------------------------------------------------------------------
            // TEXT (drawn after the sprite on the SAME object, and after all
            //       sprites of earlier objects by virtue of the scene order)
            // ------------------------------------------------------------------
            if (TextRenderer* text_renderer = game_object->getComponent<TextRenderer>()) {
                // Empty text is a no-op draw. Empty font key means the script has
                // not configured the component yet — skip so we don't spam the
                // ResourcesManager with a bogus key.
                if (text_renderer->getText().empty()) return;
                if (text_renderer->getFontKey().empty()) return;

                // 1) Font: looked up (and created on first use) by the
                //    ResourcesManager, keyed by (logical key, point size). The
                //    logical key is NOT a path — the ResourceManager resolves it.
                const FontHandle font = resources.loadFont(
                    text_renderer->getFontKey(), text_renderer->getFontSize());
                if (font == 0) return;   // ResourceManager already logged the failure

                // 2) Text texture: rasterized once and cached by (text, font
                //    handle, color) inside the SDLRenderer. Same triple returns
                //    the SAME TextureHandle in O(1), so a score HUD calling this
                //    every frame does no FreeType work after the first frame.
                const TextureHandle text_tex = renderer.getTextTexture(
                    font, text_renderer->getText(), text_renderer->getColor());
                if (text_tex == 0) return;   // SDLRenderer already logged the failure

                // 3) Natural pixel size of the rasterized text. drawSprite below
                //    draws it at 1:1 — no scaling means no sampling artifacts on
                //    the glyph edges.
                int text_w = 0;
                int text_h = 0;
                renderer.measureText(text_tex, text_w, text_h);
                if (text_w <= 0 || text_h <= 0) return;

                // 4) Center the text on the Transform position, matching the
                //    SpriteRender / BoxCollider convention (Transform = center).
                //
                //    Rounding to INTEGER pixels: fractional coordinates cause the
                //    bitmap glyphs to sample half-pixel boundaries and look blurry.
                //    The owner's Transform may still be fractional (physics keeps
                //    sub-pixel accuracy) — we only round at draw time for the text
                //    pass. Sprites stay un-rounded: they blur gracefully because of
                //    bilinear filtering, but text bitmaps do not.
                const float cx = transform->getX();
                const float cy = transform->getY();
                const int drawX = static_cast<int>(cx - text_w * 0.5f);
                const int drawY = static_cast<int>(cy - text_h * 0.5f);

                const Rect src{ 0.0f, 0.0f, 0.0f, 0.0f };     // 0×0 → full texture
                const Rect dst{ static_cast<float>(drawX),
                                static_cast<float>(drawY),
                                static_cast<float>(text_w),
                                static_cast<float>(text_h) };

                // 5) Tint = white (no modulation). The color was already BAKED
                //    into the texture by getTextTexture(), because color is part
                //    of the cache key. Passing the same color again here as a
                //    tint would multiply the channels twice and darken the text.
                //    When a script calls set_color(...), the next getTextTexture
                //    misses the cache (different key) and rasterizes a new
                //    texture with the new color; this line stays white.
                renderer.drawSprite(text_tex, src, dst, 0.0f,
                                    Color{ 255, 255, 255, 255 });
            }
        });
    }

    void RenderSystem::drawColliders(Scene* scene, IRenderer& renderer) {
    scene->forEachObject([&renderer](GameObject* obj) {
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