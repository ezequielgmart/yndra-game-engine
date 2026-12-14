#pragma once

#include "components/behaviour/custom_behaviour.h"
#include "world/event_bus.h"   // EventBus::Token needs the full definition


/*
 * GameManager
 * -----------
 * Persistent, engine-reactive "conductor" of levels. It is the ONLY object that
 * knows the level flow:
 *   - It subscribes to PlayerDiedEvent (published by LifesSystem).
 *   - On PlayerDied it schedules a reload of the current/next level.
 *   - The actual SceneManager::loadScene() is deferred to onUpdate (a safe point),
 *     because destroying the scene inside the event dispatch would be unsafe.
 *
 * It MUST be flagged DontDestroyOnLoad so SceneManager preserves it across a
 * reload (keeping this subscription alive).
 */
namespace aurora { class GameObject; }

class GameManager : public aurora::CustomBehaviour {

public:

    using CustomBehaviour::CustomBehaviour; 

    ~GameManager() override;

    void onInit() override;
    void onUpdate(float dt) override;


private:

    // Set by the PlayerDiedEvent handler; consumed in onUpdate at a safe point
    // so we never destroy the scene mid-dispatch.
    bool reload_pending_ = false;

    aurora::EventBus::Token player_died_token_ = 0;
    bool subscribed_ = false;
};

