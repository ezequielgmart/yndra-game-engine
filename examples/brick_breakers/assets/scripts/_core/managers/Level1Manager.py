"""

"""

import aurora
from objs.brick.BrickSpawner import BRICK_WIDTH, BRICK_HEIGHT, spawn_brick
"""


"""
ROWS = 4
COLS = 7
ORIGIN_X = 150
ORIGIN_Y = 100

TRANSITION_DURATION = 0.6      # seconds, constant (linear) speed
TRANSITION_START_Y = -300.0    # grid transform Y at the start (offscreen top)

class Level1Manager(aurora.CustomBehaviour):

    def on_init(self):   

        self._rebuilding = False
        self.grid = None
        self.total_bricks = 0 
        self._transition_active = False
        self._transition_t = 0.0
        self._pending_rebuild = False

        self.build_brick_grid()

        self.token = aurora.event_bus.subscribe("BrickHitEvent", self.update_bricks_count)

    def on_destroy(self):
        aurora.event_bus.unsubscribe("BrickHitEvent", self.token)        
        

    def on_update(self, dt): 
        
        scene = aurora.world.get_active_scene()

        if scene is None:
            #debug
            return

        self._update_transition(dt)

        # Rebuild only when the wave is exhausted AND we are not already in
        # the middle of a rebuild.
        # CHECK TWO SOURCES: the flag set by the event handler, and the live
        # counter (kept so a missed event can never stall the game).
        wave_exhausted = self.total_bricks <= 0 or self._pending_rebuild

        if wave_exhausted and not self._rebuilding and not self._transition_active:
            self._rebuilding = True
            self._pending_rebuild = False

            # SAFE POINT: on_update runs AFTER Scene::flushDestroyRequests(),
            # so destroyed bricks are already gone and no physics step is in
            # progress. Instantiating the new wave here cannot re-enter the
            # collision loop.
            self.build_brick_grid()

            self._rebuilding = False

            aurora.play_sfx("new_wave", 1)

    # ---- transition ---------------------------------------------------------

    def _start_transition(self):
        """Places the grid above the screen and arms the descent."""
        if self.grid is None:
            return
        t = self.grid.get_transform()
        if t is None:
            return
        t.set_y(TRANSITION_START_Y)   # Y-DOWN: negative = above the screen
        self._transition_t = 0.0
        self._transition_active = True

    def _update_transition(self, dt):
        """Moves the grid linearly from TRANSITION_START_Y up to 0."""
        if not self._transition_active or self.grid is None:
            return
        t = self.grid.get_transform()
        if t is None:
            self._transition_active = False
            return

        self._transition_t += dt
        if self._transition_t >= TRANSITION_DURATION:
            # Snap to the exact final position to avoid leftover float drift.
            t.set_y(0.0)
            self._transition_active = False
            self._transition_t = 0.0
            return

        # Constant speed: p goes 0 -> 1 linearly, y goes START_Y -> 0.
        p = self._transition_t / TRANSITION_DURATION
        y = TRANSITION_START_Y * (1.0 - p)
        t.set_y(y)

    # ---- wave build ---------------------------------------------------------

    def build_brick_grid(self):
        scene = aurora.world.get_active_scene()
        if scene is None:
            return

        # Destroy the previous wave's container so it does not leak and so no
        # stale parent/child link survives into the new wave.
        # The bricks themselves are already destroy-requested by BrickHealth;
        # requestDestroyTree() will mark any survivors under the old grid too.
        if self.grid is not None:
            self.grid.request_destroy()

        self.grid = None

        # Parent container: an empty GameObject at (0,0) with only its
        # mandatory Transform.
        self.grid = scene.create_game_object("brick_grid", 0.0, 0.0)

        origin_x: float = ORIGIN_X
        origin_y: float = ORIGIN_Y
        step_x: float = BRICK_WIDTH + 6.00
        step_y: float = BRICK_HEIGHT + 8.00

        launched: int = 0

        for _row in range(ROWS):
            for _col in range(COLS):
                x = origin_x + _col * step_x
                y = origin_y + _row * step_y

                # Unique id per brick so scene.find_by_name() and debug output
                # stay unambiguous (a shared "brick" id makes find_by_name
                # always return the first brick).
                brick = spawn_brick(scene, x, y, f"brick_{_row}_{_col}")
                if brick is not None:
                    brick.set_parent(self.grid)
                launched += 1

        # Assign wave size ONCE after the full loop (never mid-loop) so the
        # counter never holds an intermediate value between rows.
        self.total_bricks = launched

        # Arm the intro: grid is offscreen top and will slide to y=0.
        self._start_transition()

    def update_bricks_count(self, event_payload):

        self.total_bricks -= 1

        # Do NOT call build_brick_grid() here: this runs inside the physics
        # collision callback. Just flag the intent; on_update() consumes it.
        if self.total_bricks <= 0:
            self._pending_rebuild = True

        print(f"total bricks: {self.total_bricks}")

 


   