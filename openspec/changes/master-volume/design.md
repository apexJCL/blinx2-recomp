# Design: master volume

## D1. One gain on the final mix

`mcpx_apu_monitor_frame` (`src/apu/apu_core.c`) builds each 256-sample
stereo period. When the period is not muted, it mixes the extra sources
in (`mix_into`), then hands the period to `apu_wav_write`,
`xa2_submit_samples` and `waveout_submit`. The gain runs between the mix
and those three calls:

    apu_master_gain_apply(&period[0][0], MIXER_FRAME_SAMPLES * 2);

Every producer (VP plus DSP JIT, the interpreter, the stub and the
lightweight path) feeds this period, and every host output reads it, so
one call covers both the SDL and the Win32 hosts. The WAV dump takes the
gain too, so a dump matches what the player hears; at 100 it is unchanged.
The FMV player has no audio path of its own.

## D2. The curve

The level is a percent `p`, 0..100. The gain is `(p/100)^2` in Q15:

    g = (p*p*32768 + 5000) / 10000     (0 at p <= 0, 32768 at p >= 100)

A squared fraction is close to how loudness is heard: 50 is -12 dB and 25
is -24 dB. A linear fraction would put almost the whole audible range in
the slider's top third. Each sample becomes `(s*g + 16384) >> 15`,
saturated to int16. A gain at or below unity cannot overflow, but the
clamp keeps the stage safe if the range ever grows.

## D3. Unity is bit-identical

`apu_master_gain_apply` returns before touching the buffer when the level
is 100. The default therefore changes no sample, and the goldens and the
stock A/B stay valid with no new pin. The ctest `apu_gain_unity` checks
every int16 value through the default and through a 40 to 100 round trip.

## D4. Threading

The level is one `volatile int` (`g_master_volume`), the same pattern as
`g_audio_muted`. The menu thread writes it, the APU thread reads it once
per period, and an aligned int store is atomic on every host. A change
lands at the next period boundary, about 5.3 ms later. No ramp is needed:
5% steps on a period boundary make no click a player would hear.

## D5. Config and menu

- `enhance_cfg_bind_env("audio.volume", RENV_AUDIO_VOLUME)` joins the
  binds. `xbox_enhance_init` reads the key, clamps it, and sets the level
  before the guest starts. It logs only when the value is not the
  default, so a stock log is unchanged.
- The menu item is a RANGE row, `lo` 0, `hi` 100, `step` 5, `def` "100",
  live. Its `set` and `get` call `apu_master_volume_set` and
  `apu_master_volume` directly, so Cancel restores the level through the
  same path. Save writes `[audio] volume = N` like any other row.
- `xbox_enhance` links `xbox_apu` for the two calls. `apu_gain.c` has no
  dependencies, so the standalone enhance tests compile it in.

## D6. The page and its icon

The menu had no Audio page. `PAGE_AUDIO` goes between Pack and Game, with
the intro "How loud the game plays, over everything it mixes." The
toolbar icon is Lucide `volume-2`, U+E1AB.

`tools/overlay/glyphs_to_ttf.py` lists it in `LUCIDE_ICONS`, and
`third_party/lucide/lucide-subset.ttf` was rebuilt from the pinned Lucide
1.57.0 font, with its sha256 checked. `test_lucide_subset_reproduces`
passes against that source.

The menu is drawn at native display resolution and sized only by
`ui_scale`, like every other page. The new tab moves the toolbar by one
slot, so the page draw sums in `tests/enhance_menu` were repinned after
the shots were checked.

## D7. Gates

- Toolkit: the ctest `tests/apu_gain` (unity, clamp, scale);
  `tests/enhance_menu` `test_volume_row` (live row, steps, Cancel, Save,
  start-time read and clamp); the overlay icons check;
  `tests/posix_ctest.sh build/posix-ctest`; and the
  `tools/overlay/test_glyphs_to_ttf.py` reproduce test.
- Game: a Mac BLiNX 2 build against the toolkit worktree, the Metal
  golden (stock, `RECOMP_MENU=0`, so the gain stage is a no-op), and
  `build-all` with `TOOLKIT=`.
- Later, on the Deck: an audible check in BLiNX 1 and 2 (100, 50 and 0).
  Then the D3D11 goldens on the PC.
