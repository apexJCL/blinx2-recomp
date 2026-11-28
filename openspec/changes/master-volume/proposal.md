# Master volume on the menu's Audio page

## Why

The games mix at very different levels. JSRF plays near -18 LUFS-I and
BLiNX 2 near -27, so a player switching between them reaches for the
system volume every time. Steam Deck players also have no in-game control
when the game is louder than the rest of the system. Every game takes its
sound through the same toolkit APU, so one control there serves all of
them.

## What changes

- **Toolkit gain stage (`src/apu/apu_gain.{c,h}`).** One master level,
  0 to 100 percent, applied once to the final mix in
  `mcpx_apu_monitor_frame`. That is the one point every path passes: the
  DSP JIT, the interpreter, the stub and the software mixer, before the
  WAV dump and the host output (SDL3 on POSIX, XAudio2 or waveOut on
  Windows). At 100 the multiply is skipped, so the default output is
  bit-identical to stock.
- **Config key `audio.volume`**, int 0..100, default 100, and its
  override `RECOMP_AUDIO_VOLUME` (a `recomp_env` config row in the
  enhancements layer). The menu saves it in `config/config.toml` like the
  other settings, and an out-of-range value is clamped with one log line.
- **Menu: a new Audio page** between Pack and Game, with one live RANGE
  row, "Master volume", 0 to 100 in steps of 5. Its toolbar icon is
  Lucide `volume-2` (U+E1AB), added to the committed icon subset.
- **Docs:** toolkit `docs/runtime/config.md` (the key, the live list, the
  page list, the env row) and this repo's `docs/env.md`.

There is no per-game code, because every game gets the page with the
toolkit.

## Not in scope

- Per-bus volumes (music, effects, voice). The APU sees voices, not
  buses: the games route them through their own DSP programs, so a bus
  split would be per game and would need a mod.
- A gain above unity. Boosting would clip the loud games; the quiet ones
  are a loudness-normalisation question (a later item, if the user wants
  one).
- The CLI's new-game `config.default.toml` template. It lists a
  selection, not every key: it has no `overlay.stats`, `overlay.ui_fit` or
  `input.mouse_*`. So it gets no `audio.volume` line, and the default of
  100 needs none.
