
import aurora


class HudLives(aurora.CustomBehaviour):

    def on_init(self):
        self.hud_text = None
        self.token = None

        self.hud_text = self.game_object.get_text_render()

        if self.hud_text is None:
            print("[HudLives] warning: TextRenderer not attached to this entity")

        # Subscribe first, then publish the sync request.
        self.token = aurora.event_bus.subscribe("LivesChanged", self._on_lives_changed)
        aurora.event_bus.publish("LivesSyncRequest", {})

        # Subscribe first, then request sync so we never miss the reply.
        self.token = aurora.event_bus.subscribe("LivesChanged", self._on_lives_changed)
        aurora.event_bus.publish("LivesSyncRequest", {})

    def on_destroy(self):
        if self.token is not None:
            aurora.event_bus.unsubscribe("LivesChanged", self.token)
            self.token = None

    def on_update(self, dt):
        pass

    def _on_lives_changed(self, payload):
        
        print(f"[HUD] _on_lives_changed")
        if self.hud_text is None:
            return
        lives = payload.get("lives", 0)

        self.hud_text.set_text(f"Lives x ({lives})")