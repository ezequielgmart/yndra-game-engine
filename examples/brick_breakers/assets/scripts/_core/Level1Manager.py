"""

"""

import aurora 
import objs.brick.BrickSpawner as BrickSpawner
from objs.brick.BrickSpawner import BRICK_WIDTH, BRICK_HEIGHT 

"""


"""
ROWS = 3
COLS = 10 
SPAWNER = BrickSpawner.BrickSpawner()
ORIGIN_X = 100 
ORIGIN_Y = 100

class Level1Manager(aurora.CustomBehaviour):


    is_bricks_grid_fully_loaded:bool = False  

    def on_init(self):   

        #debug only
        print("[Level 1 manager] -> loaded")

        self.build_brick_grid()

        


    def build_brick_grid(self): 
        scene = aurora.world.get_active_scene()

        # debug
        print(f"[Level1Manager] scene = {scene}")

        if scene is None:
            #debug
            print("[Level1Manager] no active scene -> bricks not spawned")
            return

        origin_x: float = ORIGIN_X
        origin_y: float = ORIGIN_Y
        step_x: float = BRICK_WIDTH + 4.00
        step_y: float = BRICK_HEIGHT + 8.00

        created: int = 0

        for _row in range(ROWS):
            for _col in range(COLS):
                x = origin_x + _col * step_x
                y = origin_y + _row * step_y
                SPAWNER.spawn_brick(scene, x, y)

                created += 1





   