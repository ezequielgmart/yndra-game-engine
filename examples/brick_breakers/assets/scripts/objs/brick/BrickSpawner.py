import aurora

BRICK_WIDTH = 66.0
BRICK_HEIGHT = 30.0
COLLIDER_COVERAGE_PCT = 0.9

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

        go.add_component("SpriteRender")
        go.add_component("BrickHealth")

        sprite = go.get_sprite_render()

        if sprite is not None:
            sprite.set_sprite_path("block_blue")
            sprite.set_width(BRICK_WIDTH)
            sprite.set_height(BRICK_HEIGHT)

        go.add_component("BoxCollider")

        collider = go.get_box_collider()
        if collider is not None:
            collider.set_width(BRICK_WIDTH * COLLIDER_COVERAGE_PCT)
            collider.set_height(BRICK_HEIGHT * COLLIDER_COVERAGE_PCT)
        
        # TODO: BrickHealthSystem
