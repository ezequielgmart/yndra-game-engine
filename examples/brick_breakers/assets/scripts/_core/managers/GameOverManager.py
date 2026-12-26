import aurora

LAST_SCORE_KEY = "last_score"

class GameOverManager(aurora.CustomBehaviour):

    def on_init(self):

        self.score_text = None

        scene = aurora.world.get_active_scene()
        if scene is not None:
            score_label = scene.find_by_name("final_score_label")
            if score_label is not None:
                self.score_text = score_label.get_text_render()

        if self.score_text is None:
            print("[Game Over Manager] warning: score TextRenderer not found")

        # Pull the stored value: no event, no ordering races, works even on a
        # fresh boot where nothing has been stored yet (default 0).
        score = aurora.world.get_value(LAST_SCORE_KEY, 0)
        
        if self.score_text is not None:
            self.score_text.set_text(f"FINAL SCORE: {score}")

    def on_update(self, dt):
        if aurora.Input.is_key_down(aurora.Key.Space):
            aurora.SceneManager.load_scene("level_1")