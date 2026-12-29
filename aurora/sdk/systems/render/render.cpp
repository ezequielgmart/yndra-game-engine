// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#include "render.h"
#include "scene/scene.h"
#include "game_objects/game_object.h"

#include "components/transform/transform.h"
#include "components/transform/rect_transform.h"
#include "components/render/sprite_render.h"
#include "components/colliders/box_collider.h"      
#include "components/colliders/circle_collider.h"   
#include "components/render/text_render.h"    
#include "components/render/text_render.h"
#include "components/render/shape_render.h"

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
                
                // Size: for a UI node (RectTransform) the rect's size IS the sprite size;
                // otherwise fall back to the SpriteRender's own width/height (world-space).
                float width  = sprite->getWidth();
                float height = sprite->getHeight();

                // drawX/drawY = top-left of the drawn quad.
                // World-space (no RectTransform): center the sprite on the Transform.
                float drawX = transform->getX() - width * 0.5f;
                float drawY = transform->getY() - height * 0.5f;

                if (auto* rt = game_object->getComponent<RectTransform>()) {
                    const Vec2  piv  = rt->getPivot();
                    width  = rt->getWidth();
                    height = rt->getHeight();

                    // RectTransform::getX()/getY() is the resolved WORLD CENTER of the rect.
                    // Recover the rect's left/bottom (Y up) then place the quad so its own
                    // pivot aligns with the rect pivot (same math as the text branch).
                    const float cx = transform->getX();
                    const float cy = transform->getY();
                    const float rectLeft   = cx - width  * 0.5f;
                    const float rectBottom = cy - height * 0.5f;
                    const float pivotWorldX = rectLeft   + piv.x * width;
                    const float pivotWorldY = rectBottom + piv.y * height;

                    // Quad top-left = pivotWorld - pivot * quadSize (pivot of quad == rect pivot).
                    drawX = pivotWorldX - piv.x * width;
                    drawY = pivotWorldY - piv.y * height;
                }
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
            // SHAPE (a textured-less rectangle: solid fill or outline only)
            // ------------------------------------------------------------------
            if (ShapeRender* shape = game_object->getComponent<ShapeRender>()) {
                // Resolve full size: prefer the RectTransform size when present
                // (UI space), otherwise fall back to the ShapeRender's own size.
                float width  = shape->getWidth();
                float height = shape->getHeight();

                // RectTransform::getX()/getY() is already the WORLD CENTER of
                // the rect (see RenderSystem comments for sprite/text). We only
                // need the resolved size; the transform position is the center.
                if (auto* rt = game_object->getComponent<RectTransform>()) {
                    width  = rt->getWidth();
                    height = rt->getHeight();
                }

                if (width > 0.0f && height > 0.0f) {
                    // Center -> top-left, matching SpriteRender/BoxCollider.
                    const float drawX = transform->getX() - width  * 0.5f;
                    const float drawY = transform->getY() - height * 0.5f;
                    const Rect dst{ drawX, drawY, width, height };

                    renderer.drawRect(dst, shape->getColor(), shape->isFilled());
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

       

            // 4) Compute where the text box is drawn.
            //
            // If the owner has a RectTransform, the TEXT BOX pivot aligns with the rect
            // pivot. RectTransform::getX()/getY() already returns the
            // rect's WORLD center (resolved in Transform::ensureWorld via anchor/pivot/
            // size), so we recover the rect's pivot point in world and place the text
            // box so its own (same) pivot sits there.
            //
            // Without a RectTransform we keep the old behavior (Transform = center).
            const float cx = transform->getX();
            const float cy = transform->getY();
            float drawXf;
            float drawYf;

            if (auto* rt = game_object->getComponent<RectTransform>()) {
                const Vec2  piv   = rt->getPivot();            // 0..1 inside the rect
                const float rectW = rt->getWidth();
                const float rectH = rt->getHeight();

                // Rect center is (cx, cy). Recover the rect's pivot point in world (Y up):
                // rectLeft = cx - rectW/2 ; pivot point = rectLeft + piv.x*rectW
                // Same on Y.
                const float pivotWorldX = cx - rectW * 0.5f + piv.x * rectW;
                const float pivotWorldY = cy - rectH * 0.5f + piv.y * rectH;

                // Place the text box so ITS pivot point (piv.x, piv.y) lands on the rect
                // pivot point. Text box top-left = pivotWorld - piv * textSize.
                drawXf = pivotWorldX - piv.x * text_w;
                drawYf = pivotWorldY - piv.y * text_h;
            } else {
                // Fallback: no RectTransform -> center on the Transform, as before.
                drawXf = cx - text_w * 0.5f;
                drawYf = cy - text_h * 0.5f;
            }

            // Round to integer pixels (bitmap glyphs blur on half-pixel boundaries).
            const int drawX = static_cast<int>(drawXf);
            const int drawY = static_cast<int>(drawYf);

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