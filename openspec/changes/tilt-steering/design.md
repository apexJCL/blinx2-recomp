## Context

The toolkit's input layer already has one extra pad source, the touch
controls (`src/input/touch.c`, archived change touch-controls). Its shape
is the template here: a pure model in `src/input` that tests run on every
host, an SDL feed that only the window thread calls, a hook pointer in
`input_core.c` that is NULL while the feature is off, the config keys in
`src/enhance`, and the menu rows on the Controls page.

SDL3's sensor API reports, for a phone held in its natural (portrait)
orientation, X to the right, Y to the top and Z out of the screen. The
accelerometer reads +g away from the earth (a phone upright in portrait
reads +9.8 on Y); the gyroscope reads radians per second, counter-clockwise
positive about each axis. The axes stay fixed to the device when the
screen rotates. Samples arrive as `SDL_EVENT_SENSOR_UPDATE` on the thread
that pumps events, which is the window's loop.

## Goals / Non-Goals

Goals: steering by tilt on Android and iOS, off by default, offered only
where a game opted in; the stick that tilt drives chosen by the game;
calibrated, both landscape directions, dead zone, range, smoothing and
invert; never fighting a real pad or the touch stick; no change to stock
or the goldens.

Non-goals: tilt on desktops or on a pad's own motion sensors (DualSense,
Switch Pro, the Deck's IMU); tilt for anything but one stick axis; a
per-game response curve (a game that wants one has its own mod, as AM's
`jp_handling` stick curve already is).

## Decisions

### D1. What "tilt" measures: rotation about the screen normal

The phone is held in landscape like a steering wheel, and turning it
clockwise (as the player sees it) steers right. That is a rotation about
the device's Z axis. The model tracks the gravity vector **g** in device
coordinates and takes the in-plane angle

    theta = atan2(g.x, g.y)          (degrees)

which is 0 upright in portrait, +90 with the device's right edge up and
-90 with its left edge up. A clockwise turn by phi lowers theta by phi, so

    steer = wrap(theta_centre - theta)          (right positive)

Tilting the phone back (screen toward the face, the usual grip) shrinks
the in-plane part of **g** but leaves its angle, so the grip's pitch does
not steer. When the in-plane part falls under 0.30 g (the phone near
flat) the angle is undefined: after 0.1 s (a jolt keeps the last steer)
the model holds no steering value and the arbiter passes the pad
through (D6). It steers again only past 0.40 g, so a grip near the edge
does not flicker. Samples with a NaN or an infinity are dropped.

Rejected: pitch or the roll about the long axis (the "tilt forward and
back" of some games). Turning the wheel is what the user asked for and
what phone racers use.

### D2. The filter: a complementary filter on the gravity vector

Each gyroscope sample rotates the estimate:

    g += dt * (g x w)

(a world-fixed vector seen from a device turning at **w** moves by
-w x g). Each accelerometer sample pulls it toward the measured vector:

    g += (1 - a) * (acc - g),   a = tau / (tau + dt)

Filtering the vector, not theta, matters: a yaw about the world's
vertical while the phone is tilted back puts rotation on the device's Z
axis, but leaves **g** where it is, so it does not steer. A filter on
theta with the Z rate alone would steer and then drift back.

`tilt.smoothing` (s, 0..1) sets tau:

- with a gyroscope, tau = 0.05 + 0.75 s seconds (0.43 s at the default):
  the gyroscope gives the response, the accelerometer only removes its
  drift and the hand's shake;
- with none, tau = 0.02 + 0.25 s (0.15 s at the default), a plain low
  pass, which is the lag such a phone costs.

dt comes from the sensor's timestamp when it has one, else from the
caller's clock, and is held to 0..0.1 s so a gap (the app in the
background) does not throw the estimate. A repeated or out-of-order
timestamp counts 0 and leaves the clock where it was. `RECOMP_DEBUG=tilt_nogyro`
ignores the gyroscope, for a feel comparison and in case a platform's
gyroscope axes disagree with its accelerometer's.

### D3. Calibration and orientation

The centre is theta at a re-centre, taken at the next valid sample after
it is asked for. Asked for when:

- tilt turns on (start with `tilt.enabled = true`, or the menu);
- the app comes back from the background (the player re-grips);
- the menu's "Re-centre" action, the `tilt_centre` touch button, or a
  mod's `tilt_recentre()` (AM: a race starting).

A re-centre takes the pose held, exactly: what the menu's Re-centre and
the CENTRE button promise. (A first version snapped it to the nearest
quadrant and kept only up to 30 degrees of grip; the review found that a
surprise.)

Both landscape directions: the centre moves to the opposite landscape
once the estimate has held within 15 degrees of it for 0.5 s of the
accelerometer's own time (gyroscope samples add nothing, so the sensors'
rates do not matter). Only the opposite: a game played in landscape
never takes a portrait centre, which would read as full lock, and a turn
through portrait does not stop there.

- After SDL reports a new display orientation, nothing steers until the
  turn arrives (the event may come before the filter catches up). The
  wait is given up once the old pose was held a second (the system
  rotated with the phone still), or after 10 seconds.
- With no event the opposite pose is followed too: no one steers 180
  degrees.

Before any re-centre has run the model has no centre and steers nothing.

### D4. The axis value

With dead zone d and range R (degrees):

    |steer| <= d            ->  0
    otherwise               ->  sign(steer) * min(1, (|steer| - d) / (R - d)) * 32767

so a tilt just past the dead zone moves the stick a little, and R is
full lock. `tilt.invert` flips the sign. The value goes into the guest
field `tilt.axis` names (`sThumbLX`, ...), right and up positive as the
pad map's.

Ranges: `tilt.range` 10..90 (default 30), `tilt.dead_zone` 0..10
(default 2, and held under range - 5), `tilt.smoothing` 0..1 (default
0.5). Out of range is held to it, with a `[TILT]` line.

### D5. Where it enters the pad

`input_core.c` calls the tilt hook from `probe()` on port 0 after the
pad map, on any connected answer: a real pad on slot 0 or the touch
controls. Every reader of port 0 goes through `probe` (`GetState`,
`GetPadState`, `IsConnected`), so the USB pad model and a title's own
glue see tilt with no change. The flip tick's
`xbox_input_backend_read_host` and the menu do not: tilt steers the
game, never the menu.

With no pad and the touch controls off, port 0 stays disconnected and
tilt drives nothing: tilt is a stick, and the game still needs a
throttle. That is the phone's normal case anyway (the touch controls are
on by default there).

The hook returns a change count that `probe` adds to `dwPacketNumber`,
so a title that reads edges by the packet number sees each tilt change,
as the touch pad's packet does.

The keyboard merge runs after, as for any pad.

### D6. Last input wins

- **A real pad always wins.** `probe` passes the source: when a backend
  pad answered, tilt leaves the axis to it whatever it reads (a phone
  clipped into a Backbone or a Kishi must not steer). Tilt weighs only
  against the touch controls.
- Against the touch stick, two owners, TILT and PAD. The touch source
  reports which sticks a finger holds. The stick is *active* while a
  finger holds it (even at its centre) or its value on the axis is past
  0.2 of full travel.
- PAD takes over at once whenever the stick is active, and the steer is
  kept again at every active probe, so a phone that drifted while the
  stick steered is not a turn once the stick is let go.
- TILT takes back only when the stick has rested 200 ms (a stick swung
  through its centre is not let go) **and** tilt has moved more than
  max(dead zone, 2) degrees from the kept steer.
- TILT starts as the owner when tilt turns on.
- While the owner is TILT and tilt has a value, the axis is tilt's; in
  every other case the pad's value passes unchanged (no blend, so the two
  never fight).
- A game may shut tilt (mod API v15 `tilt_gate(0)`): it then has no
  value, and the pad passes.

### D7. Offered, and the game's opt-in

Offered = the build is for Android or iOS, `tilt.axis` is not `none`,
and an accelerometer answered (`SDL_GetSensors`, read once on the window
thread after `SDL_InitSubSystem(SDL_INIT_SENSOR)`, which runs only when
the first two hold). The menu shows the group only when offered.
`tilt.enabled = true` on a host where it is not offered is ignored with a
line.

The game's opt-in is `tilt.axis` in its `config.default.toml`, the file
it already uses for `[touch]` layouts and every other per-game default.
A player's `config.toml` could set it too; that is their call, the same
as for any key. No `game.toml` key and no CLI change: the CLI stages
`config.default.toml` as it is.

### D8. The sensors' life

`tilt_sdl.c`, on the window thread each pass:

- offered and enabled: open the accelerometer (and the gyroscope when
  listed, unless `tilt_nogyro`), and log `[TILT] on: accelerometer +
  gyroscope` once;
- not enabled: close them (no battery cost while off);
- no sample for 250 ms while open (the app paused, a sensor that stopped):
  the model is told, holds no value, and the pad passes through;
- the app going to the background closes them; they open again after
  the foreground event, which also re-centres;
- an accelerometer listed that will not open keeps the group on the
  Controls page (the switch the player turned on stays in sight), and the
  Sensors row says it did not open.

Samples come as `SDL_EVENT_SENSOR_UPDATE` events. They wake the window
loop at the sensor's rate (about 50 to 100 Hz each) only while tilt is
on; the loop already wakes for every frame.

### D9. The touch button and the menu

- `tilt_centre` is a touch control (a pill labelled CENTRE, default place
  x 0.30, y 0.08, 56 points, clear of White, Back and the menu button in
  the default layout). It is shown only while tilt is on, and re-centres
  when its finger lifts over it. `hide` and `layout.tilt_centre` work as
  for any control.
- The Controls page gets a "Tilt steering" group when offered: Tilt
  steering (on/off), Full lock at (range), Dead zone, Smoothing, Invert,
  and Re-centre (an action row). Changes apply live; Save writes them as
  for any row.

### D10. The mod API (v15)

- `void (*tilt_recentre)(void)`: ask for a re-centre (D3).
- `void (*tilt_gate)(int open)`: shut (0), tilt has no value and the pad
  or the touch stick passes; open (1) is the start. For a game whose
  menus read the stick tilt drives.

Any thread; both do nothing while tilt is off. A mod checks `api->size`
before calling them, so it builds and runs on an older toolkit without
them.

AM's menus do read the left stick: in its front-end, replay and other
non-race pad modes `sub_000ACD00` turns it past magnitude 32 into held,
repeating d-pad presses. AM's `tilt_race_mod.c` reads the race state once
a frame (`on_frame`; `gs = MEM32(0x918DA0)`):

- the gate is open only while the player drives: `gs+3 == 4`,
  `gs+4 == 1`, `gs+0x43 == 1`, not paused (`gs+0x3B`), the countdown
  `gs+0xE8` at 0, and player 0's `+0x6F1` and `+0x71A` both 0, as
  steering_func tests;
- it re-centres on the grid: when the countdown starts and again at its
  "1" (60 frames left). The first version re-centred in
  `set_car_base_data`, which runs during the loading screen.

It has no settings and no descriptor, so it adds no Mods page row, and
reports itself inactive so the `[ENHANCE] mods=` token (and the goldens)
stay as they were.

### D11. Tests

`tests/input_tilt` links `tilt.c` and `input_core.c` with a fake backend
and feeds synthetic samples:

- the angle: upright portrait 0, both landscapes +-90, a turn of +-15
  degrees each way in both landscapes steers right and left with the
  right sign; a pitched-back grip gives the same steer;
- the axis maths: dead zone, range, the clamp at full lock, invert,
  every axis name into its guest field;
- calibration: quadrant snap and kept offset, the 30-degree drop, an
  orientation change keeping the offset, no value before calibration and
  with the phone flat;
- the filter: gyroscope-only rotation moves the estimate, a yaw about
  the vertical with the phone pitched back does not steer, a step in the
  accelerometer settles within a few tau;
- the arbiter: tilt owns at start, the pad takes over past 0.2 or while
  a finger holds the touch stick, the kept steer follows the active
  stick, tilt takes back only after 200 ms at rest and a turn, a stick
  reversing through its centre after the phone drifted, a phone at rest
  never takes over; a real pad always has the axis, the gate;
- robustness: NaN and infinite samples, repeated, backward and
  variable sample times, the near-flat band, the other landscape at
  50/100/200 Hz and with gyroscope samples between;
- through the core: port 0's state carries the tilt value and the packet
  moves; with the hook unset the backend's state is untouched; port 1 is
  never touched.

`tests/input_touch` covers `tilt_centre` (hidden unless tilt is on,
hit, the lift calling the re-centre, its zone clear of its neighbours in
the default and AM's layouts) and the source's held-stick bits.
`tests/enhance_tilt` runs the keys as a desktop and as a phone: the
switch forced off on a desktop, the clamps, the dead zone held under a
new range.

## Risks / Trade-offs

- **Platform axis conventions.** SDL documents one convention; if a
  platform's gyroscope sign disagrees with its accelerometer the filter
  fights itself. `tilt_nogyro` is the escape hatch, and the feel test on
  both phones is the gate.
- **A wake per sensor sample** while on. The loop's pass is cheap
  (no present unless a frame came), and off costs nothing.
- **Port 0 only.** Tilt is for one player on one phone.
