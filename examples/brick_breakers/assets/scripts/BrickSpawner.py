import aurora

BRICK_WIDTH = 66.0
BRICK_HEIGHT = 30.0

# TODO: move this to a prefab obj
class BrickSpawner(aurora.CustomBehaviour):


    def on_init(self): 
        pass 

    def spawn_brick(self, scene, x:float, y:float): 
        if scene is None:
            return None

        go = aurora.world.create_game_object(scene, "brick", x, y)

        if go is None: 

            return None; 

        sprite = go.add_component("SpriteRender")

        sprite.set_sprite_path("block_blue")
        sprite.set_width(BRICK_WIDTH)
        sprite.set_height(BRICK_HEIGHT)

        collider = go.add_component("BoxCollider")

        collider.set_width(BRICK_WIDTH)
        collider.set_height(BRICK_HEIGHT)

        # TODO: BrickHealthSystem
