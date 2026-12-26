
import aurora

LAST_SCORE_KEY = "last_score"


class GameManager(aurora.CustomBehaviour):

    def on_init(self):

        # Reset the stored score at boot so a previous session cannot leak in.
        aurora.world.set_value(LAST_SCORE_KEY, 0)

        self.game_object.dont_destroy_on_load()

        self.score_token = aurora.event_bus.subscribe(
            "ScoreChanged", self._on_score_changed)

        self.token = aurora.event_bus.subscribe(
            "PlayerDiedEvent", self._on_player_died)

        aurora.SceneManager.load_scene("main_menu")

    def on_destroy(self):
        aurora.event_bus.unsubscribe("PlayerDiedEvent", self.token)
        aurora.event_bus.unsubscribe("ScoreChanged", self.score_token)

    def _on_score_changed(self, payload):

        aurora.world.set_value(LAST_SCORE_KEY, payload.get("score", 0))

    def _on_player_died(self, payload):

        aurora.SceneManager.load_scene("game_over")