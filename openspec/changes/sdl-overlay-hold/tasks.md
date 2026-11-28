# Tasks

- [x] Share `output_surface` and `output_release` between the hosts (toolkit `ITEM/sdl-overlay-hold`)
- [x] SDL host: popup, hold_save and hold_restore as resize requests
- [x] ctest `d3d11_host_sdl`: the hold's requests
- [x] reset-statics rows for the SDL host's hold state
- [x] Pack picker: a path to a listed pack shows as its name; choice values cut after the label; ctest `test_pack_abs_path`
- [x] the Linux/Proton host: native bundle under headless gamescope, menu open, back buffer at the output's size, Pack page
- [x] Gates: Mac build, POSIX ctests (0 FAIL), goldens (D3D11 the Linux/Proton host pass, Metal Mac pass), build-all (4/4 pass)
- [x] review fixes (toolkit 3941d757, d2748c21): ResizeBuffers failure returns before the back-buffer line; choice arrows placed after the label by the layout, so draw and hit test agree (`enhance_menu_layout` ctest); SDL restore kept until the drawable shows it (`d3d11_host_sdl` ctest, reopen before the ack); pack value resolved like the loader; env-forced pack row read-only (`test_pack_abs_path`)
- [x] Gates after the review: Mac build, POSIX ctests (0 FAIL), D3D11 golden on the Linux/Proton host (pass), native bundle 1280x800 hold and a reopen just after the restore (both back to 1536x960)
