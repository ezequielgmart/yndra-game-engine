
import aurora
import math

LAUNCH_SPEED     = 700.0
LAUNCH_ANGLE     = 0.30

MIN_BOUNCE_SPEED = 550.0     # floor (kept: a grazing hit must not stop the ball)
MAX_SPEED        = 1100.0    # safety ceiling against tunneling (see note above)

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

        self._pending_accel = False


    # ---- update ------------------------------------------------------------ 
    def on_update(self, dt):
        t = self.game_object.get_transform()

        if t is None: 
            return

        self._apply_pending_accel()

        # --- Input query: shoot --------------------------------------
        if self.is_attached: 
            if aurora.Input.is_key_down(aurora.Key.Up):

                self.shoot_the_ball()


        if not self.ball_is_out_of_bounds: 

            self.ball_is_out_of_bounds_watcher(t)


    # --- collision ----------------------------------------------------------- 
    def on_collision_enter(self, other):
        if self.is_attached:
            return

        # Paddle hit -> steer + accelerate. Writing velocity here is OK: the
        # paddle path is the ONE place where gameplay deliberately overrides the
        # physics reflection (it re-aims the ball anyway).
        if self.paddle is not None and other.get_id() == self.paddle.get_id():
            box = other.get_box_collider()
            other_t = other.get_transform()
            if box is not None and other_t is not None and self.body is not None:
                self._steer_after_paddle_hit(other_t, box)
            return

        # Any OTHER collider (brick, wall, ceiling, floor): DO NOT touch velocity
        # here. Physics needs to reflect it freely. We only flag that the ball
        # scored a hit, and the next on_update scales the (already reflected)
        # velocity by ACCEL_PER_HIT.
        self._pending_accel = True

    def _apply_pending_accel(self):
        # Runs from on_update AFTER the physics step already reflected the ball,
        # so scaling the velocity now preserves the reflected direction.
        if not self._pending_accel:
            return
        self._pending_accel = False

        body = self.body
        if body is None:
            return
        vx = body.get_velocity_x()
        vy = body.get_velocity_y()
        speed = math.hypot(vx, vy)
        if speed < 1.0:
            return  # degenerate -> nothing to scale
        new_speed = max(MIN_BOUNCE_SPEED, min(MAX_SPEED, speed))
        if new_speed <= speed:
            return  # already at ceiling -> leave it
        scale = new_speed / speed
        body.set_velocity(vx * scale, vy * scale)

    def _accelerate_on_any_hit(self):
        # Multiplies current speed by ACCEL_PER_HIT without changing direction,
        # then clamps to the same [MIN_BOUNCE_SPEED, MAX_SPEED] range. Uses the
        # same ceiling as the paddle path so brick hits accelerate identically.
        body = self.body
        if body is None:
            return
        vx = body.get_velocity_x()
        vy = body.get_velocity_y()
        speed = math.hypot(vx, vy)
        if speed < 1.0:
            return  # degenerate -> do nothing; the paddle path will seed it
        new_speed = max(MIN_BOUNCE_SPEED, min(MAX_SPEED, speed))
        if new_speed <= speed:
            return  # already at ceiling -> leave the velocity untouched
        scale = new_speed / speed
        body.set_velocity(vx * scale, vy * scale)

    def on_trigger_enter(self, other):
        pass  # no triggers in level_1 at this stage

    def on_trigger_exit(self, other):
        pass

    # --------- GAME LOGIC METHODS ------------------ 
         
    def _steer_after_paddle_hit(self, paddle_t, box):
        body = self.body
        if body is None:
            return

        # Read current velocity: Body2D exposes separate axis getters.
        vx = body.get_velocity_x()
        vy = body.get_velocity_y()
        speed = math.hypot(vx, vy)

        if speed < 1.0:
            # Degenerate velocity (e.g. right after kinematic handoff):
            # seed with the launch direction so we never lose the ball's heading.
            angle = 0.0
            speed = LAUNCH_SPEED
        else:
            # Angle measured from "straight up"; positive = to the right.
            angle = math.atan2(vx, -vy)

        # Steer by where the ball hits the paddle (unchanged).
        t = self.game_object.get_transform()
        ball_x = t.get_x() if t is not None else 0.0
        half_w = box.get_width() * 0.5
        offset = 0.0
        if half_w > 0.0:
            offset = max(-1.0, min(1.0, (ball_x - paddle_t.get_x()) / half_w))
        angle += offset * MAX_UP_ANGLE * SPIN_INFLUENCE

        # Normalize angle into the allowed cone (unchanged).
        sign_x = 1.0 if angle >= 0.0 else -1.0
        mag = max(MIN_UP_ANGLE, min(MAX_UP_ANGLE, abs(angle)))
        angle = sign_x * mag


        speed = speed
        speed = max(MIN_BOUNCE_SPEED, min(MAX_SPEED, speed))

        vx = speed * math.sin(angle)
        vy = -speed * math.cos(angle)

        body.set_is_kinematic(False)
        body.set_velocity(vx, vy)

    def reset_to_attached(self, _transform):
        # Re-attach: make the ball a child of the paddle again with the SAME local
        # offset it started with, so it sits on top of the paddle automatically.
        if self.paddle is not None:
            # 1) Make it a child again. IMPORTANT: set_parent keeps the current
            #    local value; to get the "sitting on the paddle" offset we write
            #    the local AFTER parenting (local offset 0, -32 as in the JSON).
            self.game_object.set_parent(self.paddle)
            _transform.set_local_position(0.0, -32.0)
        # Re-enter ATTACHED physics state.
        if self.body is not None:
            self.body.set_velocity(0.0, 0.0)
            self.body.set_is_kinematic(True)
        self.ball_is_out_of_bounds = False
        self.is_attached = True

    def _detach_from_parent_keep_world(self):
        """Unparent the ball but keep it visually in the same place.
        We read its CURRENT world position (get_x/get_y return WORLD per our
        contract), then clear the parent, then write that world value back as
        the new local (= world now that it is a root)."""
        t = self.game_object.get_transform()
        if t is None:
            return
        wx, wy = t.get_position()          # WORLD (existing frozen API)
        self.game_object.set_parent(None)  # become a root; local is now what it was
        t.set_position(wx, wy)             # WRITE WORLD back -> lands exactly there
            

    def shoot_the_ball(self):
        if self.body is not None and self.body.is_kinematic():
            # 1) Detach from the paddle, keeping the ball where it currently is.
            self._detach_from_parent_keep_world()

            # 2) Hand over to physics.
            self.body.set_is_kinematic(False)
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



