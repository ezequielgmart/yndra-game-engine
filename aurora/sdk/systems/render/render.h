// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.
#pragma once


namespace aurora { 

    // class GameObject; // forward class 
    class Scene; 
    class IRenderer;

    class ResourcesManager;   // forward declaration, only used by reference
    
    /*
     * RenderSystem
     ------------
     Stateless system that draws every renderable entity of a Scene.
    
     Responsibilities (and nothing else):
       - Traverse the Scene via Scene::forEachObject.
       - For each GameObject that has BOTH a Transform and a SpriteRender,
         draw the sprite at the Transform position.
    
     Design rules:
       - It KNOWS COMPONENTS, NOT ENTITIES. It never references Player, Ball,
         Brick, etc. Any object with Transform + SpriteRender is drawn.
       - It does NOT own the renderer or the scene. Both are passed in draw(),
         so the system holds no state and can be reused per frame/backend.
       - The sprite is drawn CENTERED on Transform, matching the BoxCollider
         convention (Transform.position = center of the entity).
     */
    class RenderSystem{ 

        public: 

            RenderSystem(); 

            ~RenderSystem();

            // Draws every renderable object in `scene` using `renderer`.
            // Call once per frame, between the backend's begin/end frame.
            void draw(Scene* scene, IRenderer& renderer, ResourcesManager& resources);


            // NEW: draws the collider shapes on top of sprites (debug only).
            // red by default, matching the legacy behavior.
            void drawColliders(Scene* scene, IRenderer& renderer);
    }; 
}