#include "game_manager.h"
#include "scene/scene_manager.h"
#include "components/registry/component_registry.h"
#include "world/event_bus.h"
#include "src/events/game_events.h"
#include <iostream>

GameManager::~GameManager() {
    if (subscribed_) {
        aurora::EventBus::instance().unsubscribe<brick_breakers::PlayerDiedEvent>(player_died_token_);
        subscribed_ = false;
    }
}

void GameManager::onInit() {

    getOwner()->dontDestroyOnLoad();
    
    aurora::SceneManager::loadSceneAdditive("level_1");   // records request

    std::cout << " Game start \n";

    // No need to store tokens/reload flags for the *safety* problem anymore:
    //  - unsubscribe is still needed (RAII), so keep the token.
    player_died_token_ = aurora::EventBus::instance()
        .subscribe<brick_breakers::PlayerDiedEvent>(
            [this](const brick_breakers::PlayerDiedEvent&) {
                
                std::cout << "Player died -> Game over \n";

                aurora::SceneManager::loadScene("test"); // just this line
            });
    subscribed_ = true;
}

void GameManager::onUpdate(float /*dt*/) {}


AURORA_REGISTER_COMPONENT("GameManager", GameManager)