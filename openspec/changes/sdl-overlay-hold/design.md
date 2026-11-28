# Design

## Hold on the SDL host

The backend runs on the NV2A ack thread. The window belongs to the SDL
presenter on the main thread, so the host cannot size it directly. It
can only ask, through `xbox_FramebufferWindowSwapResize`. `swap_sync`
applies the request on the next loop turn and drops it for a fullscreen
window.

- **Start.** `output_surface` saves the swap chain and the client size.
  `d3d11_host_hold_save` keeps the drawable size. Under gamescope
  (`RECOMP_HOST_GAMESCOPE`), `nv2a_present_hold_size` gives the largest
  rectangle of the client's shape in the monitor. The monitor is
  `SwapDisplay`, the desktop mode that SDL reads from gamescope's
  Xwayland. `d3d11_host_popup` asks for that size, and the swap chain
  takes it at once.
- **During the hold.** The window catches up a frame or two later, and
  dxvk scales the swap chain into it meanwhile. Off gamescope, the swap
  chain takes the drawable size and the window stays as it is, as on
  Win32.
- **End.** `output_release` calls `d3d11_host_hold_restore`, which asks
  once for the saved size. It asks even when the drawable looks
  unchanged, because the popup's request may not have been made yet.
  The swap chain goes back to the size the hold found.
- **Restore not yet made.** `SDL_SetWindowSize` is asynchronous on X11.
  Until the drawable shows the restore's size, the host's client size
  is that target, so a menu opened again a few frames after the close
  saves the size before the popup, not the popup's. The wait ends when
  the drawable is the target, becomes a third size (a fullscreen
  switch), a popup or client resize replaces the request, or after
  500 ms (a window manager that refused the size).

`restyle` has no meaning on SDL: the hold never restyles the window.
