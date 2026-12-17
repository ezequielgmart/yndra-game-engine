import aurora

SPEED_PER_SECOND = 500.00 
K_MIN_X = 75.00 
K_MAX_X = 710.00

class PaddleController(aurora.CustomBehaviour): 

    def on_init(self): 
        pass 

    def on_update(self, dt): 

        inp = aurora.world.get_input()
        go = self.game_object
        t = go.get_transform()

        if t is None: 
            return 

        speed_per_second = SPEED_PER_SECOND
        delta = dt * speed_per_second

        next_x = t.get_x()


        if inp is not None and inp.is_key_down(aurora.Key.Left):

            next_x -= delta

        if inp is not None and inp.is_key_down(aurora.Key.Right):

            next_x += delta

        if next_x < K_MIN_X: 
            next_x = K_MIN_X

        if next_x > K_MAX_X:
            next_x = K_MAX_X

        t.set_position(next_x, t.get_y())

        