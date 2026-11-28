# The overlay's output hold on the SDL D3D11 host

## Why

The tracker item (toolkit f3488d41) and the tracker item (123209b2) made the in-game menu
draw at the display's own pixels. While the menu is open, plus a 1.5 s
tail, the D3D11 backend holds a surface the size of the output, and under
gamescope the window grows to the largest rectangle of its own shape in
the monitor. Only the Win32/DXGI host does this. The SDL host that native
Linux bundles run (dxvk-native, `DXVK_WSI_DRIVER=SDL3`) stubs
`output_surface`, `d3d11_host_popup` and the hold's save and restore. On
the Deck under gamescope the menu is therefore drawn into the frame-sized
surface (1536x960 at render.scale 2) and gamescope scales it to 1280x800.
It follows render.scale and is soft at scale 1, which the tracker item fixed
everywhere else.

## What changes

- `nv2a_pb_d3d11.c`: `output_surface` and `output_release` are shared by
  both hosts, not only Win32.
- `d3d11_host_sdl.c`:
  - `d3d11_host_popup` asks the presenter for the hold's size;
  - `d3d11_host_hold_save` keeps the drawable size;
  - `d3d11_host_hold_restore` asks for that size back.

  All three are resize requests that the presenter makes on the main
  thread (`xbox_FramebufferWindowSwapResize`). The window's style, place
  and fullscreen stay the presenter's.
- The `d3d11_host_sdl` ctest covers the hold's requests.
- Metal on macOS already holds (`fbm_present`, f3488d41). No change.
- The Pack page (`enhance_menu.c`). A Linux install's launch.env names
  the pack by its absolute path. The picker listed that path as
  an extra choice, and the row drew it over its own "Pack" label, so the
  page looked as if no pack was set. Now:
  - a path to a pack in the textures folder shows as that pack's name.
    The two name the same file (dev and inode; `_fullpath` on Windows),
    so the list has no second slot for it;
  - a choice value wider than the room after its label is cut there.
  - The `enhance_menu` ctest covers an absolute path to a listed pack.

## Out of scope

- A present.fullscreen switch made from the open menu on the SDL host.
  `d3d11_host_fullscreen` is a no-op there (the presenter owns
  fullscreen), so the release resizes only the swap chain, as before.
- A popup made before a fullscreen toggle. SDL remembers the popup's size
  as the window's windowed geometry, so leaving fullscreen comes back at
  the popup's size.
