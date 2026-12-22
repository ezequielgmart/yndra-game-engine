"""

    ---------------------------------------
        ball_motor.py
    ---------------------------------------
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

LAUNCH_SPEED = 700.0
LAUNCH_ANGLE = 0.30

MIN_BOUNCE_SPEED = 400.0
MAX_BOUNCE_SPEED = 600.0
MIN_UP_ANGLE = math.radians(15.0)
MAX_UP_ANGLE = math.radians(60.0)
SPIN_INFLUENCE = 0.35

OUT_DISPLAY_Y = 1000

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


    # ---- update ------------------------------------------------------------ 
    def on_update(self, dt):
        t = self.game_object.get_transform()

        if t is None: 
            return
        # --- ATTACHED: follow the paddle horizontally -----------------------
        if self.is_attached: 
            self.follow_the_paddle(t)


        # --- Input query: shoot --------------------------------------
        if self.is_attached: 
            if aurora.Input.is_key_down(aurora.Key.Up):

                print("[BallMotor] Up is HELD this frame (true)")
                self.shoot_the_ball()
            else:
                print("[BallMotor] Up is NOT down")

        if not self.ball_is_out_of_bounds: 

            self.ball_is_out_of_bounds_watcher(t)

    # -- lifecycle ----------------------------------------------------------- 
    def on_enable(self):
        print("[BallMotor.py] on_enable")

    # --- collision ----------------------------------------------------------- 
    def on_collision_enter(self, other):
        if self.is_attached:
            return
    
        if self.paddle is None or other.get_id() != self.paddle.get_id():
            return
        
        box = other.get_box_collider()
        other_t = other.get_transform()

        if box is None or other_t is None:
            return
        if self.body is None:
            return

        self._steer_after_paddle_hit(other_t, box)

    def on_trigger_enter(self, other):
        pass  # no triggers in level_1 at this stage

    def on_trigger_exit(self, other):
        pass

    # --------- GAME LOGIC METHODS ------------------ 
         
    def _steer_after_paddle_hit(self, paddle_t, box):
            body = self.body
            if body is None:
                return

            # Body2D exposes separate axis getters (get_velocity_x / get_velocity_y),
            # NOT a combined get_velocity(). Read both and recompose locally.
            vx = body.get_velocity_x()
            vy = body.get_velocity_y()
            speed = math.hypot(vx, vy)

            if speed < 1.0:
                # Degenerate velocity (e.g. right after kinematic handoff).
                # Seed with the launch direction so we never lose the ball's heading.
                angle = 0.0
                speed = LAUNCH_SPEED
            else:
                # Angle measured from "straight up"; positive = to the right.
                angle = math.atan2(vx, -vy)

            t = self.game_object.get_transform()
            ball_x = t.get_x() if t is not None else 0.0
            half_w = box.get_width() * 0.5
            offset = 0.0
            if half_w > 0.0:
                offset = max(-1.0, min(1.0, (ball_x - paddle_t.get_x()) / half_w))

            angle += offset * MAX_UP_ANGLE * SPIN_INFLUENCE

            sign_x = 1.0 if angle >= 0.0 else -1.0
            mag = max(MIN_UP_ANGLE, min(MAX_UP_ANGLE, abs(angle)))
            angle = sign_x * mag

            speed = max(MIN_BOUNCE_SPEED, min(MAX_BOUNCE_SPEED, speed))
            vx = speed * math.sin(angle)
            vy = -speed * math.cos(angle)

            body.set_is_kinematic(False)
            body.set_velocity(vx, vy)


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
                    paddle_t.get_y() - 30.0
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
            # Semantically we are no longer attached to the paddle.
            self.is_attached = False
            vx = LAUNCH_SPEED * math.sin(LAUNCH_ANGLE)
            vy = -LAUNCH_SPEED * math.cos(LAUNCH_ANGLE)
            self.body.set_velocity(vx, vy)

    def ball_is_out_of_bounds_watcher(self, t): 

        if t.get_y() > OUT_DISPLAY_Y: 

            print("Ball out of bounds")

            self.ball_is_out_of_bounds = True

            self.reset_to_attached(t)
            aurora.event_bus.publish("BallLostEvent", { "remainingLives": 0 })



