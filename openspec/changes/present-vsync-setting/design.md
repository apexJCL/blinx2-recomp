## The mode

The mode lives in `nv2a_backend_common.c`, outside `nv2a_host_opts`. Those options are requested from the menu and applied at the walker's flip. Vsync is read by the presenter on its own thread, which on the SDL host is not the walker. So the mode is a separate relaxed atomic.

The API:
- `nv2a_host_vsync_set(mode)` stores the mode. Any value out of range is stored as `STOCK`.
- `nv2a_host_vsync_mode()` returns the mode.
- `nv2a_host_vsync(stock)` returns 1 for `ON` and 0 for `OFF`. For `STOCK` it passes the presenter's own answer through.
- `nv2a_host_vsync_stock(env, dflt)` gives a presenter's stock answer from the raw `RECOMP_PRESENT_VSYNC`:
  - unset or `stock`: `dflt`;
  - `on`: 1; `off`: 0;
  - any other value: the older rule, on unless the value is empty or starts with `0`.
  The words must not fall to the older rule. If they did, `stock` would read as on and turn the D3D11 backend's stock off into on.

A build without the enhance layer never stores a mode. Every presenter then answers as before.

## The presenters

| Presenter | Stock | How it switches |
|---|---|---|
| D3D11 backend (`nv2a_pb_d3d11.c`) | interval 0 | the interval for each `IDXGISwapChain_Present` is taken at the flip. One `[d3d11] present.vsync: sync interval N` line is logged when it leaves stock or changes after that |
| Win32 framebuffer (`gpu_present.c`) | interval 1 | taken at each present. The function's return value, "this present was paced", follows it |
| SDL renderer (`fb_present_sdl.c`) | on | `SDL_SetRenderVSync` on the present thread, when the answer changes |
| Metal layer (`fb_present_metal.m`) | on | `displaySyncEnabled` on the layer (`fbm_set_vsync`), on the present thread |
| d3d8 GL (legacy) | always on | not wired; see the proposal |

Under dxvk-native, interval 1 is FIFO and interval 0 is MAILBOX or IMMEDIATE. That matches what `RECOMP_PRESENT_VSYNC` already did.

## Config, env and menu

- `xbox_enhance_init` reads the key. A raw env of `1` or `0` maps to `on` or `off`. Any other env value that is not `stock`, `on` or `off` (`yes`, empty, `00`) still wins over the file: the mode stays stock and each presenter reads the env by its older rule (`nv2a_host_vsync_stock`), so the env acts exactly as before this change. A file value goes through `enhance_cfg_choice`, and an invalid one warns and falls to stock.
- A value other than stock is logged as `[ENHANCE] present.vsync=<v>`, so the stock log is byte for byte the same as before.
- The menu row is a choice row (`stock`, `on`, `off`), live like `present.pacing`.
  - While the env is set, the row shows as forced.
  - A code default becomes the row's stock: Reset and Save treat it as the default.

## Goldens

At stock, nothing new is logged and every presenter keeps its interval, so no golden changes. `golden.py`'s `ENHANCE_STOCK` gains `present.vsync = stock`. A golden run that logs any other value is refused, which is the pin the notes asked for.
