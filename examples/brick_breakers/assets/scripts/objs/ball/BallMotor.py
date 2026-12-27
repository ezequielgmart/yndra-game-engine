
import aurora
import math

LAUNCH_SPEED     = 500.0
LAUNCH_ANGLE     = 0.30

MIN_BOUNCE_SPEED = 400.0     # floor (kept: a grazing hit must not stop the ball)
MAX_SPEED        = 700.0    # safety ceiling against tunneling (see note above)

ACCELERATION = 1.05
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

    # ---- update ------------------------------------------------------------
    def on_update(self, dt):
        t = self.game_object.get_transform()
        if t is None:
            return

        # --- Input query: shoot -------------------------------------------
        if self.is_attached:
            if aurora.Input.is_key_down(aurora.Key.Up):
                self.shoot_the_ball()

        if not self.ball_is_out_of_bounds:
            self.ball_is_out_of_bounds_watcher(t)

    # --- collision ----------------------------------------------------------
    def on_collision_enter(self, other):
        if self.is_attached:
            return


        aurora.play_sfx("ball_bounce", 1)
        # Paddle hit -> steer + accelerate (the ONLY place where we override
        # velocity / speed).
        if self.paddle is not None and other.get_id() == self.paddle.get_id():
            src = other.get_audio_source_2d()
            if src is not None:
                src.play()
                
            box = other.get_box_collider()
            other_t = other.get_transform()
            if box is not None and other_t is not None and self.body is not None:
                self._steer_after_paddle_hit(other_t, box)
            return

        # Any other collider (brick, wall, ceiling, floor): DO NOT touch the
        # velocity. Physics reflects it freely and the speed is preserved.
        pass

    def on_trigger_enter(self, other):
        pass  # no triggers in level_1 at this stage

    def on_trigger_exit(self, other):
        pass

    # --------- GAME LOGIC METHODS ------------------

    def _steer_after_paddle_hit(self, paddle_t, box):
        body = self.body
        if body is None:
            return

        # Read current velocity (Body2D exposes separate axis getters).
        vx = body.get_velocity_x()
        vy = body.get_velocity_y()
        speed = math.hypot(vx, vy)

        if speed < 1.0:
            # Degenerate velocity (e.g. right after kinematic handoff):
            # seed with the launch direction so we never lose the heading.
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

        # Accelerate ONLY on paddle hits, then clamp to the safety range.
        speed = max(MIN_BOUNCE_SPEED, min(MAX_SPEED, speed * ACCELERATION))

        vx = speed * math.sin(angle)
        vy = -speed * math.cos(angle)



        body.set_is_kinematic(False)
        body.set_velocity(vx, vy)

    def reset_to_attached(self, _transform):
        # Re-attach: make the ball a child of the paddle again with the SAME
        # local offset it started with, so it sits on top of the paddle.
        if self.paddle is not None:
            self.game_object.set_parent(self.paddle)
            _transform.set_local_position(0.0, -32.0)
        # Re-enter ATTACHED physics state.
        if self.body is not None:
            self.body.set_velocity(0.0, 0.0)
            self.body.set_is_kinematic(True)
        self.ball_is_out_of_bounds = False
        self.is_attached = True

    def _detach_from_parent_keep_world(self):
        """Unparent the ball but keep it visually in the same place."""
        t = self.game_object.get_transform()
        if t is None:
            return
        wx, wy = t.get_position()          # WORLD
        self.game_object.set_parent(None)  # become a root
        t.set_position(wx, wy)             # write WORLD back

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
            self.ball_is_out_of_bounds = True
            
            aurora.play_sfx("ball_loss", 1)

            self.reset_to_attached(t)
            aurora.event_bus.publish("BallLostEvent", { "remainingLives": 0 })