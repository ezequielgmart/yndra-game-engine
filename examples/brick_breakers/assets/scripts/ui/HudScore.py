
import aurora


class HudScore(aurora.CustomBehaviour):

    def on_init(self):
        self.hud_text = None
        self.token = None
        self.event = "ScoreChanged"

        self.hud_text = self.game_object.get_text_render()

        if self.hud_text is None:
            print("[HudScore] warning: TextRenderer not attached to this entity")

        self.token = aurora.event_bus.subscribe(self.event, self._update_score)



    def on_destroy(self):
        if self.token is not None:
            aurora.event_bus.unsubscribe(self.event, self.token)
            self.token = None

    def on_update(self, dt):
        pass

    def _update_score(self, payload):
        
        if self.hud_text is None:
            return
        
        score = payload.get("score", 0)
    
        if score > 9999: 
            
            self.hud_text.set_text(f"{score}")

        elif score > 999:
            
            self.hud_text.set_text(f"0{score}")

        elif score > 99:
            
            self.hud_text.set_text(f"00{score}")

        else: 

            self.hud_text.set_text(f"000{score}")



