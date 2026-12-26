import aurora 

class BrickHealth(aurora.CustomBehaviour):

    def on_init(self):
        self.hitpoints = 1
        self._dead = False

    def on_update(self, dt):

        pass 

    def on_collision_enter(self, other):

        # Ignore everything after the first lethal hit.
        if self._dead:
            return
        
        if other.get_circle_collider() is None:
            return     

        self.got_hit()        

    def got_hit(self): 

        self._dead = True

        aurora.event_bus.publish("BrickHitEvent", { })
        self.game_object.request_destroy()