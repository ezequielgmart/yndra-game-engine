"""
ball_motor.py
-------------
Python port of the C++ BallMotor behaviour  .

Two states, mirroring the C++ behaviour:
  - ATTACHED: the ball follows the paddle horizontally (Body2D is kinematic,
    physics does NOT integrate it).
  - FREELY MOVING (after shoot): physics moves the ball; on collision with a
    BoxCollider (the paddle) we re-launch it with an angle based on WHERE it
    hit the box. The script never mentions "paddle" or any game-specific type:
    it only asks the generic "does `other` have a BoxCollider?" -> engine stays
    agnostic to game logic.

Class name MUST be PascalCase for the module name: the bridge converts
"ball_motor" -> "BallMotor" automatically (snake_case -> PascalCase).
"""
import aurora
import math

LAUNCH_SPEED = 500.0
MAX_ANGLE =  0.52359877  # 60 degrees in radians
LAUNCH_ANGLE = 0.30

OUT_DISPLAY_Y = 700

class BallMotor(aurora.CustomBehaviour):

    def on_init(self):
        # Resolve the paddle GameObject by name from the active scene.
        self.paddle = None
        self.ball_is_out_of_bounds = False 
        self.is_attached = True

        scene = aurora.world.get_active_scene()
        if scene is not None:
            self.paddle = scene.find_by_name("paddle-1")

        go = self.game_object
        # Cache our own components once (they do not change during lifetime).
        t = go.get_transform()
        self.body = go.get_body2d()

        # Start attached: physics should NOT integrate this body yet.
        if self.body is not None:
            self.body.set_is_kinematic(True)
            self.body.set_velocity(0.0, 0.0)

        print(f"[BallMotor.py] on_init: id={go.get_id()} "
              f"name={go.get_name()} "
              f"paddle={'found' if self.paddle else 'MISSING'}")
                
        self._prev_p = False
        self._prev_r = False


    # ---------------------------------------------------------------- update
    def on_update(self, dt):
        t = self.game_object.get_transform()

        if t is None: 
            return
        # --- ATTACHED: follow the paddle horizontally -----------------------
        if self.is_attached: 
            self.follow_the_paddle(t)


        # --- Input query: Space to shoot --------------------------------------
        if aurora.Input.is_key_down(aurora.Key.Up):
            self.shoot_the_ball()


        # --- DEBUG: Edge detect R: reload once per press --------------------------
        r_down = aurora.Input.is_key_down(aurora.Key.R)

        if r_down and not self._prev_r:
            print("[BallMotor.py] R pressed -> reloading level_1")
            aurora.SceneManager.load_scene("level_1")
        self._prev_r = r_down

        if not self.ball_is_out_of_bounds: 

            self.ball_is_out_of_bounds_watcher(t)

    # ------------------------------------------------------------- lifecycle
    def on_enable(self):
        print("[BallMotor.py] on_enable")

    def on_disable(self):
        print("[BallMotor.py] on_disable")

    def on_destroy(self):
        print(f"[BallMotor.py] on_destroy: id={self.game_object.get_id()}")

    # -------------------------------------------------------------- collision
    def on_collision_enter(self, other):
        # Generic bounce: if `other` is a box, re-launch based on where the
        # ball is relative to the box center. No game-specific type needed.
        box = other.get_box_collider()
        if box is None:
            return
        other_t = other.get_transform()
        if other_t is None:
            return

        if self.body is None:
            return
        
        t = self.game_object.get_transform()
        ball_x = t.get_x() if t is not None else 0.0
        half_w = box.get_width() * 0.5
        # offset in [-1, 1]: -1 = left edge, +1 = right edge
        offset = max(-1.0, min(1.0, (ball_x - other_t.get_x()) / half_w))

        angle = offset * MAX_ANGLE                 # radians
        vx =  LAUNCH_SPEED * math.sin(angle)
        vy = -LAUNCH_SPEED * math.cos(angle)       # up (negative Y)

        self.body.set_is_kinematic(False)
        self.body.set_velocity(vx, vy)

    def on_trigger_enter(self, other):
        pass  # no triggers in level_1 at this stage

    def on_trigger_exit(self, other):
        pass

    # --------- GAME LOGIC METHODS ------------------ 
         
    def reset_to_attached(self, _transform):
        self.is_attached = True
        self.ball_is_out_of_bounds = False

        if self.paddle is not None:
            paddle_t = self.paddle.get_transform()
            if paddle_t is not None:
                # Snap X AND Y back onto the paddle, so the ball is no longer
                # off-screen and the watcher will not re-trigger next frame.
                # Mirror the C++ "paddle_t->getY() - 16.0f" offset (ball sits on top).
                _transform.set_position(
                    paddle_t.get_x(),
                    paddle_t.get_y() - 16.0
                )

        # Re-enter ATTACHED physics state: kinematic so physics ignores it,
        # and zero velocity so it does not drift.
        if self.body is not None:
            self.body.set_velocity(0.0, 0.0)
            self.body.set_is_kinematic(True)

    def follow_the_paddle(self, _transform): 

        if self.body is not None and self.body.is_kinematic():

            if self.paddle is not None:

                paddle_t = self.paddle.get_transform()
                if paddle_t is not None:
                    _transform.set_position(
                        paddle_t.get_x(),
                        _transform.get_y())        

    def shoot_the_ball(self): 

        if self.body is not None and self.body.is_kinematic():
            self.body.set_is_kinematic(False)
            vx = LAUNCH_SPEED * math.sin(LAUNCH_ANGLE)
            vy = -LAUNCH_SPEED * math.cos(LAUNCH_ANGLE)
            self.body.set_velocity(vx, vy)

    def ball_is_out_of_bounds_watcher(self, t): 

        if t.get_y() > OUT_DISPLAY_Y: 

            print("Ball out of bounds")

            self.ball_is_out_of_bounds = True

            self.reset_to_attached(t)
            aurora.event_bus.publish("BallLostEvent", { "remainingLives": 0 })



