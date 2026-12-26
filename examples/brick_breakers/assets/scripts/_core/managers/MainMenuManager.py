"""

Register
"""

import aurora 


class MainMenuManager(aurora.CustomBehaviour):

    def on_init(self):         
        #debug only
        print("[Main Menu Manager ] -> init")
        print("[Main Menu Manager]...")
        

    def on_destroy(self):
        pass 

    def on_update(self, dt): 

        if aurora.Input.is_key_down(aurora.Key.Space):
            
            aurora.SceneManager.load_scene("level_1")


   