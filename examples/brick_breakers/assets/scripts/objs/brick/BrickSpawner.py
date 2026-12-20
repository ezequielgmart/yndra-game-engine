import aurora

BRICK_WIDTH = 66.0
BRICK_HEIGHT = 30.0
COLLIDER_COVERAGE_PCT = 0.9

class BrickSpawner(aurora.CustomBehaviour):


# TODO: move this to a prefab obj
    def on_init(self): 
        pass 

    def spawn_brick(self, scene, x: float, y: float, brick_id: str = "brick"):
        if scene is None:
            return None
        # Instantiate the shared prefab (all components come from Brick.json).
        # x/y override the prefab's Transform position.
        return aurora.world.instantiate_prefab("BrickBase", brick_id, x, y)