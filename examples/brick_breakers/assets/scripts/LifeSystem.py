import aurora 

class LifeSystem(aurora.CustomBehaviour):

    def on_init(self):

        self.lifes_remaining = 1

        
        self.token = aurora.event_bus.subscribe("BallLostEvent", self.lose_life)


        print(f"Life system activated. Lifes remaining ({self.lifes_remaining}) ")

    def on_destroy(self):
        aurora.event_bus.unsubscribe("BallLostEvent", self.token)

    def on_update(self, dt):

        pass 

    def lose_life(self, event_payload):

        self.lifes_remaining -= 1

        print(f"[Player] -> lose a life. Lifes remaining {self.lifes_remaining}")

        if self.lifes_remaining < 0:
            print("[LifeSystem] -> publishing PlayerDiedEvent")
            aurora.event_bus.publish("PlayerDiedEvent", {})
            # Reset lives for the next level/scene.
            self.lifes_remaining = 1