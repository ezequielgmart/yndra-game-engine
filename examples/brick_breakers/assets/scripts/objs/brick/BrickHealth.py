import aurora 

class BrickHealth(aurora.CustomBehaviour):

    def on_init(self):
        print("Brick health activated")
        self.hitpoints = 1

    def on_update(self, dt):

        pass 

    def on_collision_enter(self, other):
        # Other: The other game obj
 
        if other.get_circle_collider() is None:
            return             

        print("Brick was hit")
        
        self.game_object.request_destroy()