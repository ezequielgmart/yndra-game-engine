import aurora 

INITIAL_LIVES = 3

class LifeSystem(aurora.CustomBehaviour):

    def on_init(self):

        self.life_icons = []
        self.icons_charged = False

        print(self.life_icons)
        
        self.lifes_remaining = INITIAL_LIVES


        self.token = aurora.event_bus.subscribe("BallLostEvent", self.lose_life)


    def on_destroy(self):
        aurora.event_bus.unsubscribe("BallLostEvent", self.token)        


    def on_update(self, dt):

        if not self.icons_charged: 
            
            scene = aurora.world.get_active_scene()

            if scene is not None:

                
                self.life_icons.append(scene.find_by_name("life_icon_0")) 
                self.life_icons.append(scene.find_by_name("life_icon_1")) 
                self.life_icons.append(scene.find_by_name("life_icon_2"))  

                self.icons_charged = True
               
                self.lose_life(None)

                print(self.life_icons)

    def lose_life(self, event_payload):

        self.lifes_remaining -= 1

        aurora.event_bus.publish("LivesChanged", {"lives": self.lifes_remaining})

        # Helper local: set_sprite_path lives on SpriteRender, NOT on GameObject.
        # get_sprite_render() returns the component (or None if missing).

        match self.lifes_remaining:
            case 2:
                self._set_icon_sprite(2, "ball_outline_25x25")
            case 1:
                self._set_icon_sprite(1, "ball_outline_25x25")
            case 0:
                self._set_icon_sprite(0, "ball_outline_25x25")
            case _:
                print("[Lives system] -> publishing PlayerDiedEvent")
                aurora.event_bus.publish("PlayerDiedEvent", {})
                # Reset lives for the next level/scene.
                self.lifes_remaining = INITIAL_LIVES


    def _set_icon_sprite(self, index: int, key: str) -> None:
        icon = self.life_icons[index]
        if icon is None:
            return
        sprite = icon.get_sprite_render()
        if sprite is None:
            return
        sprite.set_sprite_path(key)

    def _on_hud_request_sync(self, payload):

        # Reply to a HUD-side sync request with the current value.
        aurora.event_bus.publish("LivesChanged", {"lives": self.lifes_remaining})