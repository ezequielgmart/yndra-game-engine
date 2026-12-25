import aurora

BRICK_WIDTH = 90.0
BRICK_HEIGHT = 40.0
COLLIDER_COVERAGE_PCT = 0.9


def spawn_brick(scene, x: float, y: float, brick_id: str = "brick"):
    """Spawns one brick from the BrickBase prefab at (x, y) into `scene`.

    Plain module-level function (not a CustomBehaviour method): spawning does
    not need a component instance or an owner GameObject, and the engine only
    injects `game_object` into CustomBehaviour instances IT creates. Manually
    instantiating BrickSpawner() would produce a behaviour without owner.
    """
    if scene is None:
        return None
 
    return aurora.world.instantiate_prefab("BrickBase", brick_id, x, y)