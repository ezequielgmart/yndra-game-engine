import aurora 

INITIAL_SCORE  = 0 
SCORE_PER_HIT = 50

class ScoreSystem(aurora.CustomBehaviour):

    def on_init(self):

        self.score = INITIAL_SCORE
        self.bricks_destroyed = 0
        self.token = aurora.event_bus.subscribe("BrickHitEvent", self.update_score)


    def on_destroy(self):
        aurora.event_bus.unsubscribe("BrickHitEvent", self.token)        

    def on_update(self, dt):
        pass

    def update_score(self, event_payload):

        self.score += SCORE_PER_HIT
        self.bricks_destroyed += 1 
        aurora.event_bus.publish("ScoreChanged", { "score": self.score })