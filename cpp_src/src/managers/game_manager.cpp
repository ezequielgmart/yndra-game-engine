#include "game_manager.h"
#include "scene/scene_manager.h"
#include "components/registry/component_registry.h"
#include "world/event_bus.h"

#include "game_objects/game_object.h"

#include <iostream>

GameManager::~GameManager() {
    // RAII: drop the handler before `this` is destroyed so the bus does not
    // keep a dangling capture.
    if (subscribed_) {
        aurora::EventBus::instance().unsubscribe("PlayerDiedEvent", player_died_token_);
        subscribed_ = false;
    }
}

void GameManager::onInit() {
    getOwner()->dontDestroyOnLoad();

    aurora::SceneManager::loadSceneAdditive("level_1");   // records request

    std::cout << " Game start \n";

    // Name-based subscription. keep the token for unsubscribing in the dtor.
    player_died_token_ = aurora::EventBus::instance().subscribe(
        "PlayerDiedEvent",
        [this](const aurora::EventBus::EventPayload&) {
            std::cout << "Player died -> Game over \n";
            aurora::SceneManager::loadScene("level_1");
        });
    subscribed_ = true;
}

void GameManager::onUpdate(float /*dt*/) {}


AURORA_REGISTER_COMPONENT("GameManager", GameManager)