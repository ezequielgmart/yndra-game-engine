import aurora 

class LifeSystem(aurora.CustomBehaviour):

    def on_init(self):

        self.lifes_remaining = 3

                # Reply to HUD sync requests with the current value.
        self._sync_token = aurora.event_bus.subscribe(
            
            "LivesSyncRequest", self._on_hud_request_sync
        )

        self.token = aurora.event_bus.subscribe("BallLostEvent", self.lose_life)


    def on_destroy(self):
        aurora.event_bus.unsubscribe("BallLostEvent", self.token)        
        aurora.event_bus.unsubscribe("LivesSyncRequest", self._sync_token)

    def on_update(self, dt):

        pass 

    def lose_life(self, event_payload):

        self.lifes_remaining -= 1

        print(f"[Lives system] -> lose a life. Lifes remaining {self.lifes_remaining}")

        aurora.event_bus.publish("LivesChanged", {"lives": self.lifes_remaining})

        if self.lifes_remaining < 0:
            print("[Lives system] -> publishing PlayerDiedEvent")
            aurora.event_bus.publish("PlayerDiedEvent", {})
            # Reset lives for the next level/scene.
            self.lifes_remaining = 1

    def _on_hud_request_sync(self, payload):
        
        print(f"[Lives system] -> _on_hud_request_sync")

        # Reply to a HUD-side sync request with the current value.
        aurora.event_bus.publish("LivesChanged", {"lives": self.lifes_remaining})