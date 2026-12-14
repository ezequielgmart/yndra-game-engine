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


class BallMotor(aurora.CustomBehaviour):

    LAUNCH_SPEED = 600.0
    MAX_ANGLE = 1.04719755  # 60 degrees in radians

    # ------------------------------------------------------------------ init
    def on_init(self):
        # Resolve the paddle GameObject by name from the active scene.
        self.paddle = None
        scene = aurora.world.get_active_scene()
        if scene is not None:
            self.paddle = scene.find_by_name("paddle-1")

        # Cache our own components once (they do not change during lifetime).
        self.transform = self.game_object.get_transform()
        self.body = self.game_object.get_body2d()

        # Start attached: physics should NOT integrate this body yet.
        if self.body is not None:
            self.body.set_is_kinematic(True)
            self.body.set_velocity(0.0, 0.0)

        print(f"[BallMotor.py] on_init: id={self.game_object.get_id()} "
              f"name={self.game_object.get_name()} "
              f"paddle={'found' if self.paddle else 'MISSING'}")
                
        self._prev_p = False
        self._prev_r = False


    # ---------------------------------------------------------------- update
    def on_update(self, dt):
        # --- ATTACHED: follow the paddle horizontally -------------------------
        if self.body is not None and self.body.is_kinematic():
            if self.transform is not None and self.paddle is not None:
                paddle_t = self.paddle.get_transform()
                if paddle_t is not None:
                    self.transform.set_position(paddle_t.get_x(),
                                                self.transform.get_y())


        # --- Input query: Space to shoot --------------------------------------
        inp = aurora.world.get_input()
            
        if inp is None:
            return
        
        if (inp is not None and inp.is_key_down(aurora.Key.Space)
                and self.body is not None and self.body.is_kinematic()):
            print("[BallMotor.py] Space pressed -> shoot (launch straight up)")
            self.body.set_is_kinematic(False)
            self.body.set_velocity(0.0, -self.LAUNCH_SPEED)

        # --- Edge detect P: fire once per press ----------------------------
        p_down = inp.is_key_down(aurora.Key.P)

        if p_down and not self._prev_p and self.paddle is not None:
            print(f"[BallMotor.py] P pressed -> request_destroy paddle "
                  f"(id={self.paddle.get_id()})")
            self.paddle.request_destroy()
            self.paddle = None   # stop referencing the doomed object
        self._prev_p = p_down

                # --- Edge detect R: reload once per press --------------------------
        r_down = inp.is_key_down(aurora.Key.R)
        if r_down and not self._prev_r:
            print("[BallMotor.py] R pressed -> reloading level_1")
            aurora.SceneManager.load_scene("level_1")
        self._prev_r = r_down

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

        ball_x = self.transform.get_x() if self.transform is not None else 0.0
        half_w = box.get_width() * 0.5
        # offset in [-1, 1]: -1 = left edge, +1 = right edge
        offset = max(-1.0, min(1.0, (ball_x - other_t.get_x()) / half_w))

        angle = offset * self.MAX_ANGLE                 # radians
        vx =  self.LAUNCH_SPEED * math.sin(angle)
        vy = -self.LAUNCH_SPEED * math.cos(angle)       # up (negative Y)

        self.body.set_is_kinematic(False)
        self.body.set_velocity(vx, vy)

    def on_trigger_enter(self, other):
        pass  # no triggers in level_1 at this stage

    def on_trigger_exit(self, other):
        pass