"""
requirements / pseudocode
onInit()

1. [x] Set gameobj (container ) as dontDestroyOnLoad
2. [x] Load level 1 as  loadSceneAdditive
3. [x] Print for debug (Game start)
4. subscribe to  "PlayerDiedEvent" and send this as fn on the payload
    print: "Player died -> Game over"
    load level1

onUpdate() empty

Register
"""

import aurora 


class GameManager(aurora.CustomBehaviour):

    def on_init(self):         
        #debug only
        print("[Game manager ] -> boot the game")
        print("[Game manager]...")

        self.game_object.dont_destroy_on_load()
        
        self.token = aurora.event_bus.subscribe(
            "PlayerDiedEvent", self._on_player_died)
        
        aurora.SceneManager.load_scene("main_menu")

    def on_destroy(self):
        aurora.event_bus.unsubscribe("PlayerDiedEvent", self.token)

    def _on_player_died(self, payload):
        print("[Game manager] -> Player died... restarting level")
        # aurora.SceneManager.load_scene("level_1")


   