// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "scene_manager.h"

#include "scene/scene.h"                              
#include "world/world.h"                              
#include "utils/json_handler.h"                       
#include "game_objects/game_object.h"       
#include "data/resource_manager.h"     
      
#include "systems/render/render_types.h"  

#include "components/transform/transform.h"
#include "components/transform/rect_transform.h"
#include "components/render/sprite_render.h"
#include "components/colliders/collider.h"   
#include "components/colliders/layer.h"
#include "components/colliders/box_collider.h"
#include "components/colliders/circle_collider.h"
#include "components/body2d/body2d.h"
#include "components/scripting/script_behaviour.h"
#include "components/render/text_render.h"     
#include "components/component_base.h"      
#include "components/flat/ui_flat.h"      
#include "components/audio/audio_source_2d.h"        
#include "components/registry/component_registry.h"  
#include "components/render/text_render.h"
#include "components/render/shape_render.h"

#include <nlohmann/json.hpp>
#include <cstdio>
#include <string>
#include <string_view>
#include <mutex>
#include <vector>
#include <memory>
#include <unordered_map>

namespace aurora {

nlohmann::json deserializeLevel(const std::vector<uint8_t>& bytes,
                                const std::string& key);

namespace {

    bool        s_has_pending      = false;
    bool        s_pending_additive = false;
    std::string s_pending_key;

    /*******************************************************************************

One-time registration of every Python script as a component FACTORY.

Called once from runScene(): the registry is process-wide, so re-registering
on every scene load would only produce duplicate-name warnings.

Why here and not in Runtime: SceneManager is the piece that owns the "component
type name -> factory" contract for scenes. ResourcesManager stays responsible
for discovery (where scripts live + their names); SceneManager turns those
names into registry entries.

Each script is registered with unique = false so a GameObject may hold SEVERAL
scripts. The factory creates a ScriptBehaviour and immediately binds the
script, so by the time applyComponentData runs, the component already has a
live Python instance.

*******************************************************************************/
void registerPythonScripts(ResourcesManager& resources) {
    static std::once_flag once;

    std::call_once(once, [&resources]() {
        // getScriptNames() recursively scans scripts/ + sub-folders and
        // returns SHORT names (also regenerates scripts_index.json).
        const std::vector<std::string> names = resources.getScriptNames();

        for (const std::string& name : names) {
            // Resolve the folder-qualified module for this short name.
            const std::string module = resources.findScriptModule(name);
            // Fallback: if resolution failed (shouldn't), use the short name.
            const std::string moduleForImport = module.empty() ? name : module;

            ComponentRegistry::instance().registerFactory(
                name,                                   // key = SHORT name (matches JSON `type`)
                typeid(ScriptBehaviour),
                [moduleForImport, name](GameObject* owner) -> std::unique_ptr<Component> {
                    auto sb = std::make_unique<ScriptBehaviour>(owner);
                    // Import by qualified module, keep short name for getTypeName().
                    sb->loadScript(moduleForImport, name);
                    return sb;
                },
                /*unique=*/false);
        }
    });
}


/*******************************************************************************

    Loads every prefab's component list once per scene load.

    Returns a map  SHORT prefab name -> components array (an nlohmann::json array).
    The array is the raw "components" block of <prefabs>/<subfolders>/<Name>.json.

    Why a map and not a flat array: buildEntity() looks up a prefab by the level's
    `"prefab"` string (SHORT name), so an O(1) lookup is all it needs.

    A broken or missing prefab is reported and simply absent from the map; the
    entity that referenced it will be skipped later with its own message. Loading
    continues so one bad prefab never blanks out the whole level.

*******************************************************************************/
std::unordered_map<std::string, nlohmann::json> loadPrefabComponents(ResourcesManager& resources) {
    std::unordered_map<std::string, nlohmann::json> map;

    // Recursive scan of <assetsRoot>/prefabs (+ sub-folders); also regenerates
    // prefabs_index.json. Returns the SHORT names.
    const std::vector<std::string> names = resources.getPrefabNames();

    for (const std::string& name : names) {
        // Resolve the folder-qualified module for this SHORT name.
        const std::string module = resources.findPrefabModule(name);
        if (module.empty()) {
            std::fprintf(stderr,
                "[SceneManager] Prefab '%s' has no resolvable module; skipping.\n",
                name.c_str());
            continue;
        }

        // Raw bytes -> parsed tree (same deserializer as a level).
        const std::vector<uint8_t> bytes = resources.loadPrefabBytes(module);
        if (bytes.empty()) {
            std::fprintf(stderr,
                "[SceneManager] Prefab '%s' (%s.json) could not be read; skipping.\n",
                name.c_str(), module.c_str());
            continue;
        }

        nlohmann::json prefab;
        try {
            prefab = deserializeLevel(bytes, module);   // same bytes->tree helper
        } catch (const JsonFileException& e) {
            std::fprintf(stderr, "[SceneManager] %s\n", e.what());
            continue;
        }

        // Contract: the prefab root object holds a "components" array.
        if (!prefab.is_object() || !prefab.contains("components") ||
            !prefab["components"].is_array()) {
            std::fprintf(stderr,
                "[SceneManager] Prefab '%s' (%s.json) is invalid: expected a root "
                "'components' array.\n", name.c_str(), module.c_str());
            continue;
        }

        map.emplace(name, prefab["components"]);
    }

    return map;
}


    std::unordered_map<std::string, nlohmann::json> s_prefabCache;
    bool s_prefabCacheValid = false;

    // Returns the parsed prefab map, reusing the cache when it is still valid.
    // Populates the cache on a miss so repeated instantiations are O(1).
    const std::unordered_map<std::string, nlohmann::json>&
    getPrefabCache(ResourcesManager& resources) {
        if (!s_prefabCacheValid) {
            s_prefabCache      = loadPrefabComponents(resources);
            s_prefabCacheValid = true;
        }
        return s_prefabCache;
    }

    void invalidatePrefabCache() {
        s_prefabCache.clear();
        s_prefabCacheValid = false;
    }


/*******************************************************************************

Single place that maps a JSON `data` object onto a concrete component.
It is called right AFTER the component exists (created via the registry),
so onInit() has already run and every setter is valid.

Why a switch on typeid and not a generic reflection layer: the engine has no
reflection, and this keeps the mapping explicit, compile-checked and local.
Adding a new JSON-drivable component = adding ONE branch here.

*******************************************************************************/
void applyComponentData(Component& component, const nlohmann::json& data,
                        const std::string& entity_id) {

    const std::string& owner_name = entity_id;   
    (void)owner_name;

     // --- Py scripting
    if (dynamic_cast<ScriptBehaviour*>(&component)) {
            if (!data.is_object() && !data.is_null()) {
                std::fprintf(stderr,
                    "[scene_manager] Entity '%s': a script component expects an "
                    "object (or empty) `data` block; ignoring the given value.\n",
                    owner_name.c_str());
            }
            return;
        }

    // Defensive: a component without `data` is valid (pure marker components
    // such as PaddleController need no configuration). NOTE: this guard must
    // stay AFTER the ScriptBehaviour branch above.
    if (!data.is_object()) return;

    // ------ Layer ---------------------------------------------------------------

    if (auto* as_collider = dynamic_cast<Collider*>(&component)) {
        if (data.contains("layer") && data["layer"].is_string()) {
            as_collider->setLayer(layerFromName(data["layer"].get<std::string>()));
        }
    }

    // ---- RectTransform -------------------------------------------------------------
    // (must come BEFORE the Transform branch: RectTransform  inherits from Transform, so a plain dynamic_cast<Transform*> would also match it and steal the data as if it were {x,y}).

    if (auto* rt = dynamic_cast<RectTransform*>(&component)) {
        // Anchors: { minX, minY, maxX, maxY } (defaults preserve current values)
        if (data.contains("anchors") && data["anchors"].is_object()) {
            const auto& a = data["anchors"];
            Vec2 minV = rt->getAnchorMin();
            Vec2 maxV = rt->getAnchorMax();
            minV.x = a.value("minX", minV.x);
            minV.y = a.value("minY", minV.y);
            maxV.x = a.value("maxX", maxV.x);
            maxV.y = a.value("maxY", maxV.y);
            rt->setAnchorMin(minV);
            rt->setAnchorMax(maxV);
        }

        // Pivot: { x, y }
        if (data.contains("pivot") && data["pivot"].is_object()) {
            const auto& p = data["pivot"];
            Vec2 piv = rt->getPivot();
            piv.x = p.value("x", piv.x);
            piv.y = p.value("y", piv.y);
            rt->setPivot(piv);
        }

        // Size: { width, height }
        if (data.contains("size") && data["size"].is_object()) {
            const auto& s = data["size"];
            rt->setSize(s.value("width",  rt->getWidth()),
                        s.value("height", rt->getHeight()));
        }

        // Anchored position: { x, y }
        if (data.contains("anchoredPosition") && data["anchoredPosition"].is_object()) {
            const auto& ap = data["anchoredPosition"];
            Vec2 pos = rt->getAnchoredPosition();
            pos.x = ap.value("x", pos.x);
            pos.y = ap.value("y", pos.y);
            rt->setAnchoredPosition(pos);
        }


        return;
    }



   
    // ---- Transform ---------------------------------------------------------
    if (auto* t = dynamic_cast<Transform*>(&component)) {
        // NOTE: createGameObject() seeds x/y at 0 here; the JSON is authoritative.
        const float x        = data.value("x",        t->getX());
        const float y        = data.value("y",        t->getY());
        const float rotation = data.value("rotation", t->getRotation());
        const float scale    = data.value("scale",    t->getScale());
        t->setPosition(x, y);
        t->setRotation(rotation);
        t->setScale(scale);
        return;
    }

    // ---- UIFlat -------------------------------------------------------------
    if (auto* ui = dynamic_cast<UIFlat*>(&component)) {
        // holds the UI space size (declarative only;

        if (data.contains("width"))  ui->setWidth(data.value("width", 0.0f));
        if (data.contains("height")) ui->setHeight(data.value("height", 0.0f));
        return;
    }

    // ---- SpriteRender ("render" component) --------------------------------
    if (auto* s = dynamic_cast<SpriteRender*>(&component)) {

        /********************************* 

            The JSON already carries the CANONICAL LOGICAL KEY. The engine does not translate names: normalization (extension, folders) is the ResourcesManager's concern (devPathFor / pack keys).

        
        ****************************************/

        if (data.contains("sprite")) {
            s->setSpritePath(data.value("sprite", std::string{}));
        } else if (data.contains("texture")) {
            s->setSpritePath(data.value("texture", std::string{}));
        }
        s->setWidth(data.value("width",  s->getWidth()));
        s->setHeight(data.value("height", s->getHeight()));
        return;
    }

        // ---- ShapeRender (rect without texture) --------------------------------
    if (auto* sh = dynamic_cast<ShapeRender*>(&component)) {
        sh->setWidth(data.value("width",  sh->getWidth()));
        sh->setHeight(data.value("height", sh->getHeight()));

        if (data.contains("filled") && data["filled"].is_boolean()) {
            sh->setFilled(data["filled"].get<bool>());
        }

        // Color: same ARRAY [r,g,b,a] contract as TextRenderer. Kept in sync:
        // 4 ints 0-255; a malformed color is ignored (component keeps default).
        if (data.contains("color") && data["color"].is_array() &&
            data["color"].size() == 4) {
            const auto& c = data["color"];
            if (c[0].is_number_integer() && c[1].is_number_integer() &&
                c[2].is_number_integer() && c[3].is_number_integer()) {
                sh->setColor(Color{
                    static_cast<uint8_t>(c[0].get<int>()),
                    static_cast<uint8_t>(c[1].get<int>()),
                    static_cast<uint8_t>(c[2].get<int>()),
                    static_cast<uint8_t>(c[3].get<int>())
                });
            }
        }
        return;
    }

    // ---- UIFlat -------------------------------------------------------------

    if (auto* ui = dynamic_cast<UIFlat*>(&component)) {
        if (data.contains("width"))  ui->setWidth(data.value("width", 0.0f));
        if (data.contains("height")) ui->setHeight(data.value("height", 0.0f));
        return;
    }

    // ---- TextRenderer ("render" component, text flavor) ---------------------
    if (auto* tr = dynamic_cast<TextRenderer*>(&component)) {
        // Text/Render component: all four fields are optional in JSON — the
        // component keeps its C++ defaults if a field is missing (text_="",
        // font_key_="", font_size_=16, color_={255,255,255,255}). This lets
        // authors write minimal entries while tuning in the editor.

        if (data.contains("text") && data["text"].is_string()) {
            tr->setText(data["text"].get<std::string>());
        }

        // The font key is a LOGICAL key (e.g. "fonts/Roboto"), NOT a path.
        // Same contract as SpriteRender::sprite — the ResourceManager is the
        // only piece that resolves keys to bytes; the component just stores it.
        if (data.contains("font_key") && data["font_key"].is_string()) {
            tr->setFontKey(data["font_key"].get<std::string>());
        }

        if (data.contains("font_size") && data["font_size"].is_number_integer()) {
            tr->setFontSize(data["font_size"].get<int>());
        }

        // Color: JSON carries an ARRAY [r, g, b, a] with 4 ints (0-255).
        // We REQUIRE that exact shape: a partially-valid color would leave
        // the channels in an inconsistent state. If the JSON provides a wrong
        // shape we keep the component's current color and log (visible under
        // debug mode, harmless otherwise).
        if (data.contains("color") && data["color"].is_array() &&
            data["color"].size() == 4) {
            const auto& c = data["color"];
            if (c[0].is_number_integer() && c[1].is_number_integer() &&
                c[2].is_number_integer() && c[3].is_number_integer()) {
                tr->setColor(Color{
                    static_cast<uint8_t>(c[0].get<int>()),
                    static_cast<uint8_t>(c[1].get<int>()),
                    static_cast<uint8_t>(c[2].get<int>()),
                    static_cast<uint8_t>(c[3].get<int>())
                });
            }
        }
        return;
    }

    // ---- BoxCollider ------------------------------------------------------
    if (auto* b = dynamic_cast<BoxCollider*>(&component)) {
        b->setSize(data.value("width",  b->getWidth()),
                   data.value("height", b->getHeight()));
        return;    
    }


    // ---- CircleCollider ---------------------------------------------------
    if (auto* c = dynamic_cast<CircleCollider*>(&component)) {
        c->setRadius(data.value("radius", c->getRadius()));
        return;
    }

    // ---- Body2D -----------------------------------------------------------
    if (auto* body = dynamic_cast<Body2D*>(&component)) {
        body->setIsKinematic(data.value("is_kinematic", body->isKinematic()));
        body->setVelocity(data.value("velocity_x", body->getVelocityX()),
                          data.value("velocity_y", body->getVelocityY()));
        return;
    }

    
    // ---- AudioSource2D ----------------------------------------------------
    if (auto* a = dynamic_cast<AudioSource2D*>(&component)) {
        if (data.contains("clip") && data["clip"].is_string()) {
            a->setClipKey(data["clip"].get<std::string>());
        }
        if (data.contains("volume") && data["volume"].is_number()) {
            a->setVolume(data.value("volume", a->getVolume()));
        }
        return;
    }
    
    // Unknown drivable component: it was still created successfully (e.g. a
    // behaviour), it simply has nothing to configure from `data`.
    if (World::instance().getDebugModeOn()) std::fprintf(stderr,
                 "[SceneManager] Entity '%s': component has no data mapping; "
                 "its 'data' block was ignored.\n",
                 owner_name.c_str());
}

/*******************************************************************************

Attaches a JSON "components" array onto a GameObject.

Each entry is { "type": "...", "data": { ... } }.
- Unknown/unregistered types and malformed entries are reported and skipped.
- For UNIQUE component types that already exist, GameObject::addComponent()
  returns the EXISTING instance, so applyComponentData() overwrites its data
  (this is how a prefab + level override a Transform).
- For repeatable types (scripts) a new instance is appended.

This is the ONE place that turns a JSON component list into live components;
both the level loader (buildEntity) and runtime instantiation use it, so
prefab behavior is identical in both paths.

*******************************************************************************/
void attachComponentList(GameObject& go,
                         const nlohmann::json& list,
                         const std::string& entity_id) {
    for (std::size_t i = 0; i < list.size(); ++i) {
        const nlohmann::json& comp = list[i];

        if (!comp.is_object() || !comp.contains("type") || !comp["type"].is_string()) {
            std::fprintf(stderr,
                         "[SceneManager] Entity '%s': component #%zu skipped "
                         "(missing 'type' string).\n", entity_id.c_str(), i);
            continue;
        }
        const std::string type = comp["type"].get<std::string>();

        if (!ComponentRegistry::instance().has(type)) {
            std::fprintf(stderr,
                         "[SceneManager] Entity '%s': component '%s' skipped "
                         "(not registered).\n", entity_id.c_str(), type.c_str());
            continue;
        }

        // Registry-created. For UNIQUE types that already exist, this returns
        // the existing instance so the data below overwrites it.
        Component* created = go.addComponent(type);
        if (!created) {
            std::fprintf(stderr,
                         "[SceneManager] Entity '%s': component '%s' could not "
                         "be created.\n", entity_id.c_str(), type.c_str());
            continue;
        }

        const nlohmann::json data =
            comp.contains("data") ? comp["data"] : nlohmann::json::object();
        applyComponentData(*created, data, entity_id);
    }
}

/*

    Builds ONE entity (GameObject + all its components) into `scene`.

    Component order (Unity-style prefab override):
    1) If the entity has a "prefab" string, that prefab's components are
        attached FIRST.
    2) The entity's own "components" array is applied AFTER, so the level
        overrides matching component types (e.g. Transform) on top of the
        prefab. For UNIQUE component types, GameObject::addComponent()
        returns the existing instance so applyComponentData() overwrites it;
        for repeatable types (e.g. scripts) a new instance is appended.

    Returns false only when the entity itself is unusable (missing id, unknown
    prefab, ...).

*/


bool buildEntity(Scene& scene,
                 const nlohmann::json& entity,
                 std::size_t index,
                 const std::unordered_map<std::string, nlohmann::json>& prefabs) {
    // ---- 1) Identity -------------------------------------------------------
    // `entity_id` is mandatory: it is the GameObject name used by findByName().
    if (!entity.contains("entity_id") || !entity["entity_id"].is_string()) {
        std::fprintf(stderr,
                     "[SceneManager] Entity #%zu skipped: missing or invalid "
                     "'entity_id' (string expected).\n", index);
        return false;
    }
    const std::string entity_id = entity["entity_id"].get<std::string>();

    // ---- 2) Entity's own components array (optional but must be valid) ----
        // Renamed to "ownComponents" to distinguish it from the prefab's list
        // applied below (the lambda attachAll consumes both lists).
        if (entity.contains("components") && !entity["components"].is_array()) {
            std::fprintf(stderr,
                        "[SceneManager] Entity '%s' skipped: 'components' must be "
                        "an array.\n", entity_id.c_str());
            return false;
        }
        const nlohmann::json ownComponents =
            entity.contains("components") ? entity["components"] : nlohmann::json::array();

        // ---- 2b) Prefab lookup ------------------------------------------------
        nlohmann::json prefabComponents = nlohmann::json::array();
        if (entity.contains("prefab")) {
            if (!entity["prefab"].is_string()) {
                std::fprintf(stderr,
                            "[SceneManager] Entity '%s' skipped: 'prefab' must be "
                            "a string.\n", entity_id.c_str());
                return false;
            }
            const std::string prefabName = entity["prefab"].get<std::string>();
            auto it = prefabs.find(prefabName);
            if (it == prefabs.end()) {
                std::fprintf(stderr,
                            "[SceneManager] Entity '%s' skipped: prefab '%s' not "
                            "found.\n", entity_id.c_str(), prefabName.c_str());
                return false;
            }
            prefabComponents = it->second;   
        }

        // ---- 3) Spawn the GameObject ------------------------------------------
        GameObject* go = scene.createGameObject(entity_id);
        if (!go) {
            std::fprintf(stderr,
                        "[SceneManager] Entity '%s' skipped: createGameObject "
                        "failed.\n", entity_id.c_str());
            return false;
        }

        // Build mode ON: parent link (2nd pass) has not happened yet, so the new
        // node has no UIFlat ancestor in its chain even if it will get one later.
        // addComponent must skip the RectTransform/UIFlat validation during build.
        go->setBuildMode(true);

        // ---- 4) Attach every component: prefab first, then the entity's own ---
        auto attachAll = [&](const nlohmann::json& list) {
            for (std::size_t i = 0; i < list.size(); ++i) {
                const nlohmann::json& comp = list[i];

                if (!comp.is_object() || !comp.contains("type") ||
                    !comp["type"].is_string()) {
                    std::fprintf(stderr,
                                "[SceneManager] Entity '%s': component #%zu skipped "
                                "(missing 'type' string).\n", entity_id.c_str(), i);
                    continue;
                }
                const std::string type = comp["type"].get<std::string>();

                if (!ComponentRegistry::instance().has(type)) {
                    std::fprintf(stderr,
                                "[SceneManager] Entity '%s': component '%s' skipped "
                                "(not registered).\n", entity_id.c_str(), type.c_str());
                    continue;
                }

                // Registry-created. For UNIQUE types that already exist this
                // returns the existing instance so the data below overwrites it.
                Component* created = go->addComponent(type);
                if (!created) {
                    std::fprintf(stderr,
                                "[SceneManager] Entity '%s': component '%s' could not "
                                "be created.\n", entity_id.c_str(), type.c_str());
                    continue;
                }

                // ---- 5) Apply the component's `data` block ---------------------
                const nlohmann::json data =
                    comp.contains("data") ? comp["data"] : nlohmann::json::object();
                applyComponentData(*created, data, entity_id);
            }   // <-- cierra el `for`  (faltaba en tu pegado)
        };      // <-- cierra el lambda

        // Shared helper: same attach+data path used by both the prefab list and
        // the level's own list, so overrides behave identically everywhere.
        attachComponentList(*go, prefabComponents, entity_id);  // base (prefab)
        attachComponentList(*go, ownComponents,    entity_id);  // overrides (level)

        go->setBuildMode(false);

        return true;
    }

} // namespace

/***********************************************************

Turns the level's raw bytes into a parsed tree. TODAY the level format IS
JSON, so this is a SINGLE in-memory parse: the bytes are already in RAM, we
never touch a path here. This is the ONE place that knows the wire format,
which is what makes the future binary/pack swap a localized change.

TODO(pack/cook): when the release .data ships a BINARY level (Unity-style
  cook step), replace the body of this function with a binary deserializer.
  The rest of loadScene() stays unchanged because it only consumes a tree.

*************************************************************/

nlohmann::json deserializeLevel(const std::vector<uint8_t>& bytes,
                                const std::string& key) {
    try {
        // nlohmann can parse straight from a byte range; the "label" argument is
        // only used in error messages (stands in for the old file path).
        return nlohmann::json::parse(bytes.begin(), bytes.end(),
                                     /*cb=*/nullptr,
                                     /*allow_exceptions=*/true,
                                     /*ignore_comments=*/false);
    } catch (const nlohmann::json::exception& e) {
        // Normalize to the engine's JSON exception so callers see a familiar type.
        throw JsonFileException(key, e.what());
    }
}

// PUBLIC: just record the request. Do NOT touch the Scene here.
bool SceneManager::loadScene(const std::string& key) {
    s_pending_key      = key;
    s_pending_additive = false;   // replace mode
    s_has_pending      = true;
    return true;
}

bool SceneManager::loadSceneAdditive(const std::string& key) {
    s_pending_key      = key;
    s_pending_additive = true;    // additive mode
    s_has_pending      = true;
    return true;
}

bool SceneManager::hasPendingSceneLoad() {
    return s_has_pending;
}

// Executed by Runtime at a safe point (between frames).
bool SceneManager::processPendingSceneLoad() {
    if (!s_has_pending) return true;    
    s_has_pending = false;

    const std::string key         = s_pending_key;
    const bool        is_additive = s_pending_additive;
    s_pending_key.clear();
    s_pending_additive = false;

    // A scene (re)load may follow a prefab edit on disk: invalidate the cache
    // so the loader starts from fresh prefab data.
    invalidatePrefabCache();

    if (is_additive) {
 
        Scene* new_scene = World::instance().loadSceneAdditive(key);
        if (!new_scene) {
            std::fprintf(stderr,
                        "[SceneManager] loadSceneAdditive('%s') failed: could "
                        "not create scene.\n", key.c_str());
            return false;
        }
        return runScene(new_scene, key);
    }

    // REPLACE: load into the active scene. Keep DontDestroyOnLoad objects,
    // wipe the rest. First-ever load creates it.
    Scene* scene = World::instance().getActiveScene();

    if (!scene) {
        scene = World::instance().createScene(key);   // first-ever load
    } else {
        scene->clearAllObjectsExceptDontDestroyOnLoad();
    }
    
    return runScene(scene, key);
}

bool SceneManager::runScene(Scene* scene, const std::string& key){ 

    // The ResourcesManager also comes from World (registered by Runtime)
    ResourcesManager* resources = World::instance().getResourcesManager();
    if (!resources) {
        std::fprintf(stderr,
                    "[SceneManager] loadScene('%s') failed: no ResourcesManager "
                    "registered in World. Construct the Runtime BEFORE loading "
                    "a level.\n", key.c_str());
        return false;
    }

    // Prefabs may have been edited since the last scene load: drop the cached
    // copies so the loader re-reads them from disk for this scene.
    invalidatePrefabCache();

    registerPythonScripts(*resources);

    // ---- 3) Resolve the LOGICAL key to RAW BYTES (mode-aware) --------------
    std::vector<uint8_t> bytes = resources->loadLevelBytes(key);
    if (bytes.empty()) {
        std::fprintf(stderr,
                    "[SceneManager] loadScene('%s') failed: could not resolve "
                    "level bytes (dev: check levels_root + key; release: no "
                    "pack yet).\n", key.c_str());
        return false;
    }

    // ---- 4) Deserialize the bytes ONCE (JSON today; binary later) ----------
    nlohmann::json level;
    try {
        level = deserializeLevel(bytes, key);
    } catch (const JsonFileException& e) {
        std::fprintf(stderr, "[SceneManager] %s\n", e.what());
        return false;
    }

    // ---- 5) Locate the entities list --------------------------------------
    // Contract: { "name": "...", "game_objects": [ ... ] }
    if (!level.contains("game_objects") || !level["game_objects"].is_array()) {
        std::fprintf(stderr,
                    "[SceneManager] '%s' is not a valid level: expected a "
                    "top-level 'game_objects' array.\n", key.c_str());
        return false;
    }
    
    const nlohmann::json& entities = level["game_objects"];


    // ---- 5b) Load every prefab ONCE (SHORT name -> components array) -------
    // Prefabs are shared, scene-independent component templates; loading them
    // per scene keeps the map fresh for the current project layout.
    const std::unordered_map<std::string, nlohmann::json> prefabs =
        loadPrefabComponents(*resources);


    // ---- 6) Build entity by entity ----------------------------------------
    // A failed entity is skipped and reported; loading continues so one typo
    // does not blank out the whole level (useful while iterating on level data).
    std::size_t loaded = 0;

    
    for (std::size_t i = 0; i < entities.size(); ++i) {
        if (buildEntity(*scene, entities[i], i, prefabs)) ++loaded;
    }

    // ---- 7) Link parent -> child -----------------------------------------
    // Done as a SECOND pass because a child may declare a "parent" that is
    // defined LATER in the JSON. By now every entity exists, so findByName()
    // resolves correctly. Entities without a "parent" field stay as roots.
    for (std::size_t i = 0; i < entities.size(); ++i) {
        const nlohmann::json& e = entities[i];
        if (!e.is_object() || !e.contains("entity_id") || !e["entity_id"].is_string()) {
            continue;
        }
        if (!e.contains("parent") || !e["parent"].is_string()) {
            continue;                       // no parent declared -> root
        }
        const std::string childId  = e["entity_id"].get<std::string>();
        const std::string parentId = e["parent"].get<std::string>();

        GameObject* child  = scene->findByName(childId);
        GameObject* parent = scene->findByName(parentId);

        if (!child) {
            continue;                       // child failed to build; already logged
        }
        if (!parent) {
            std::fprintf(stderr,
                "[SceneManager] Entity '%s': parent '%s' not found; leaving as root.\n",
                childId.c_str(), parentId.c_str());
            continue;
        }
        child->setParent(parent);
    }

    // ---- 8) Post-build validation ----------------------------------------
    // Every RectTransform must now have a UIFlat ancestor. Non-blocking: the
    // scene keeps running; the error tells you which entity is mis-parented.
    scene->forEachObject([](GameObject* g) {
        if (g->getComponent<RectTransform>() != nullptr && !g->hasUIFlatAncestor()) {
            std::fprintf(stderr,
                "[SceneManager] RectTransform on entity '%s' has no UIFlat ancestor.\n",
                g->getName().c_str());
        }
    });


return true;

}

/* See scene_manager.h for the contract. Implementation notes:
   1) Prefabs are discovered with the SAME ResourcesManager scan the level
      loader uses; we reuse loadPrefabComponents() so the parse/lookup logic
      is identical and no second code path exists.
   2) The prefab's own components are attached first, then the x/y passed
      here are forced onto the Transform so runtime positioning wins
      (Instantiate(prefab, position)).
*/
GameObject* SceneManager::instantiatePrefab(const std::string& prefabName,
                                            const std::string& entityId,
                                            float x,
                                            float y) {
    // ---- 0) Resources (same dependency as runScene) ------------------------
    ResourcesManager* resources = World::instance().getResourcesManager();
    if (!resources) {
        std::fprintf(stderr,
                     "[SceneManager] instantiatePrefab('%s') failed: no "
                     "ResourcesManager registered in World.\n",
                     prefabName.c_str());
        return nullptr;
    }

    // ---- 1) Ensure Python scripts are registered (same as runScene) --------
    registerPythonScripts(*resources);

    // ---- 2) Target scene: always the ACTIVE scene --------------------------
    Scene* scene = World::instance().getActiveScene();
    if (!scene) {
        std::fprintf(stderr,
                     "[SceneManager] instantiatePrefab('%s') failed: no active "
                     "scene.\n", prefabName.c_str());
        return nullptr;
    }

    // ---- 3) Resolve the requested prefab from the shared cache ------------
    // The cache is filled on first use and reused by every following call, so
    // a wave of 28 bricks does ONE scan + ONE parse instead of 28 of each.
    const std::unordered_map<std::string, nlohmann::json>& prefabs =
        getPrefabCache(*resources);

    auto it = prefabs.find(prefabName);
    if (it == prefabs.end()) {
        std::fprintf(stderr,
                     "[SceneManager] instantiatePrefab('%s') failed: prefab not "
                     "found (check <assetsRoot>/prefabs/<name>.json and its "
                     "casing).\n", prefabName.c_str());
        return nullptr;
    }
    const nlohmann::json& prefabComponents = it->second; 

    // ---- 4) Spawn the GameObject at (x,y) ----------------------------------
    GameObject* go = scene->createGameObject(entityId, x, y);

    go->setBuildMode(true);

    if (!go) {
        std::fprintf(stderr,
                     "[SceneManager] instantiatePrefab('%s') failed: "
                     "createGameObject('%s') failed.\n",
                     prefabName.c_str(), entityId.c_str());
        return nullptr;
    }

    // ---- 5) Attach the prefab's components --------------------------------
    attachComponentList(*go, prefabComponents, entityId);

    // ---- 6) Force the runtime position: x/y wins over the prefab's Transform
    // createGameObject() already positioned the Transform at (x,y); the prefab
    // may carry its own Transform data which attachComponentList() just
    // applied, so we re-apply (x,y) here to guarantee the caller's position
    // wins. Rotation/scale from the prefab are kept.
    if (Transform* t = go->getComponent<Transform>()) {
        t->setPosition(x, y);
    }

    go->setBuildMode(false);

    return go;
}

        
    
} // namespace aurora