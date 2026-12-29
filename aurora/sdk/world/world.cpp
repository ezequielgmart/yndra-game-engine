// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at http://mozilla.org/MPL/2.0/.

#include "world.h"
#include "scene/scene.h" 
#include "systems/render/SDLRenderer.h"
#include "systems/input/SDLInput.h"
#include "systems/audio/MAudio.h" 
#include <vector>    
#include <iostream>

namespace aurora {

    class GameObject; 

    // Constructor: initialize the collision matrix to ALL-ON so nothing changes
    // until a pair is explicitly disabled.
    World::World() {
        resetLayerMatrixAllOn();
    }

    // Defined out-of-line (see world.h). unique_ptr<Scene> is destroyed here,
    // where Scene is a complete type.
    World::~World() = default;

    /* -------- Scene Ownership --------------------------------------

        Creates a fresh owned scene and makes it the active one. replacing the scene is safe: unique_ptr frees the previous one atumatically (RAII), so there is no leak even if createScene is called twice. 
    */
    Scene* World::createScene(const std::string& name) {

        auto scene = std::make_unique<Scene>(name);
        scene->setInput(_input);  
        Scene* raw = scene.get();
        _scenes.push_back(std::move(scene));   
        return raw;
    }


    // ---- World config ------------------------------------------------------
    IInput* World::getInput() const { return _input; }

    bool World::getDebugModeOn() const { return debug_mode_on; }
    bool World::getDevMode() const { return dev_mode; }

    void World::setDebugModeOn(bool value) { debug_mode_on = value; }
    void World::setDevMode(bool value) { dev_mode = value; }

    std::vector<int> World::getDisplay() const { return display; }

    /*
        --- AUDIO -----------------------------------------------------------------
         
        injection point for the audio backend (mirrors setInput).
        Builds/replaces the AudioManager around the borrowed IAudio pointer.
        Passing nullptr detaches audio: the manager is destroyed and gameplay
        audio calls become safe no-ops.
    */
    void World::setAudio(IAudio* audio) {
        _audio = audio;
        if (audio != nullptr) {
            _audio_manager = std::make_unique<AudioManager>(audio);
        } else {
            _audio_manager.reset();
        }
    }

    
    AudioManager* World::getAudioManager() const { return _audio_manager.get(); }

    void World::setDisplay(int width, int height) {
        display = {width, height};
    }

    void World::setAssetsRoot(const std::string& root) { assets_root = root; }
    const std::string& World::getAssetsRoot() const { return assets_root; }

    void World::setLevelsRoot(const std::string& root) { levels_root = root; }
    const std::string& World::getLevelsRoot() const { return levels_root; }

    void World::setResourcesManager(ResourcesManager* resources) { _resources = resources; }
    ResourcesManager* World::getResourcesManager() const { return _resources; }

    void World::setProjectConfigRoot(const std::string& root) { project_config_root = root; }
    const std::string& World::getProjectConfigRoot() const { return project_config_root; }

    void World::clearDebugConsole() {
        std::cout << "\033[2J\033[1;1H" << std::flush;
    }

    void World::setValue(const std::string& key, const nlohmann::json& value) {
        // Overwrite semantics: setting an existing key replaces it.
        values_[key] = value;
    }

    Scene* World::loadSceneAdditive(const std::string& key) {
        return createScene(key);   // createScene already appends + injects input
    }

    bool World::hasValue(const std::string& key) const {
        return values_.find(key) != values_.end();
    }
    
    nlohmann::json World::getValue(const std::string& key) const {
        auto it = values_.find(key);
        if (it == values_.end()) return nullptr;   // missing -> JSON null
        return it->second;
    }


    void World::removeValue(const std::string& key) {
        values_.erase(key);   // no-op if missing
    }

    void World::clearValues() {
        values_.clear();
    }

    const std::vector<std::unique_ptr<Scene>>& World::getScenes() const {
        return _scenes;
    }

    
    Scene* World::getActiveScene() const {
        if (_scenes.empty()) return nullptr;
        return _scenes.back().get();
    }
    
    Scene* World::findSceneByName(const std::string& key) const {
        // Iterate the VECTOR now. `_scene` was a single unique_ptr -> range-for failed.
        for (const auto& scene : _scenes) {
            if (scene && scene->getName() == key) return scene.get();
        }
        return nullptr;
    }
    GameObject* World::createGameObject(Scene* scene, const std::string& name,
                                        float x, float y) {
        // Explicit target: no guessing the active scene. Null-safe.
        if (!scene) return nullptr;
        return scene->createGameObject(name, x, y);
    }

    void World::resetLayerMatrixAllOn() {
        // Every layer collides with every layer. Build a mask with all bits set
        // for the number of layers we have.
        const std::size_t count = static_cast<std::size_t>(Layer::Count);

        const std::uint32_t all = (count >= 32)
            ? 0xFFFFFFFFu
            : ((1u << count) - 1u);

        for (std::size_t i = 0; i < count; ++i) {
            layer_mask_[i] = all;
        }
    }

    // ---- Config-driven setters ------------------------------------------------
    void World::setProjectName(const std::string& name) {
        project_name = name;
    }

    void World::setGameSceneBootKey(const std::string& key) {
        game_scene_boot_key = key;
    }
        
    // ---- Config-driven getters ------------------------------------------------
    const std::string& World::getProjectName() const {
        return project_name;
    }

    const std::string& World::getGameSceneBootKey() const {
        return game_scene_boot_key;
    }

    // ---- One-shot config application ------------------------------------------
    void World::applyProjectConfig(const ProjectConfigData& cfg) {
        setProjectName(cfg.project_name);
        setDisplay(cfg.width, cfg.height);
        setGameSceneBootKey(cfg.game_scene_boot);
        setAssetsRoot(cfg.assets_root);
        setLevelsRoot(cfg.levels_root);
    }

    void World::setLayerCollision(Layer a, Layer b, bool enabled) {
        const std::size_t ia = static_cast<std::size_t>(a);
        const std::size_t ib = static_cast<std::size_t>(b);
        const std::size_t count = static_cast<std::size_t>(Layer::Count);

        if (ia >= count || ib >= count) return;   // defensive: ignore bad layers

        // Set or clear bit ib in mask[ia], and bit ia in mask[ib] (symmetric).
        if (enabled) {
            layer_mask_[ia] |=  (1u << ib);
            layer_mask_[ib] |=  (1u << ia);
        } else {
            layer_mask_[ia] &= ~(1u << ib);
            layer_mask_[ib] &= ~(1u << ia);
        }
    }

    bool World::layersCollide(Layer a, Layer b) const {
        const std::size_t ia = static_cast<std::size_t>(a);
        const std::size_t ib = static_cast<std::size_t>(b);
        const std::size_t count = static_cast<std::size_t>(Layer::Count);

        if (ia >= count || ib >= count) return true;  // defensive: don't block

        // Collide iff bit b is set in a's mask.
        return (layer_mask_[ia] & (1u << ib)) != 0;
    }

} // end namespace aurora