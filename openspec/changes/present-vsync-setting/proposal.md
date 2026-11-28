## Why

The user (2026-11-24): vsync becomes an in-game menu setting on every game whose present path supports it. Today it is only `RECOMP_PRESENT_VSYNC`, read once at start, and each presenter has its own default: the SDL window (Metal, GL, CPU) and the Win32 framebuffer present wait for the display, and the D3D11 backend does not (`Present(0, 0)`). A player who sees tearing on D3D11, or wants less latency on Metal, has to set an environment variable.

Quantum Redshift's native Deck build wants vsync on by default there. That must be a one-line change in its own repo, not a toolkit fork.

## What changes

- A shared enhance key, `present.vsync`, with the values `stock`, `on` and `off`. It defaults to `stock`.
  - `stock` keeps each presenter's current answer exactly, so goldens do not change.
  - `on` and `off` replace that answer on every presenter.
- `RECOMP_PRESENT_VSYNC` becomes its env tier through the `recomp_env` table. The older `1` and `0` mean `on` and `off`.
- A VSync row on the menu's Render page. It is live: every presenter reads the mode at its next present.
- The default hook is the existing `enhance_cfg_set_code_default`. A game or host calls it before `xbox_enhance_init`. For QRS that is:
  `if (xbox_host_is_deck()) enhance_cfg_set_code_default("present.vsync", "on");`
- The golden tool counts `present.vsync` as a stock setting. A run that logs any other value is refused.
- The CLI's new-game `config.default.toml` template lists the key.

## Why `present.vsync` and not `display.vsync`

The tracker item suggested `display.vsync`. The `present.*` keys are the presenter's settings (`filter`, `fullscreen`, `pacing`, `surface`), while `display.*` are the guest frame's geometry (`aspect`, `overscan`, `movie`). The env name is already `RECOMP_PRESENT_VSYNC`. The naming rule maps `present.vsync` to that name, so the existing variable stays valid with no alias.

## Out of scope

- The QRS default itself, which belongs in the qrs repo.
- The legacy d3d8 GL path (`d3d8_gl.c`). It always calls `SDL_GL_SetSwapInterval(1)` and no current game presents through it.
- Flip pacing (`nv2a_flip_hold`, `present.pacing`). It is a separate control and stays one.
