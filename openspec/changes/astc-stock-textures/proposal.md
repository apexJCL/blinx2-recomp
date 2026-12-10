# ASTC stock-texture cache for GLES phones (child)

## Why

The user's test phone (Moto Edge 20 Lite, Mali-G57) has no BC/DXT textures.
The GLES backend therefore decodes every DXT texture to RGBA8 on the CPU at
its upload: in BLiNX 1's rd12 that is 401 textures, 478 MB and about 115 ms
at stage start, and each texture then sits in video memory, and is sampled,
at four to eight times its DXT size. The tracker item asks for build-time asset
optimisation for low-end mobile; its first item is an ASTC pack built from
the player's own files.

The settings profile (runs/profile-settings, 2026-12-04) since found that
the 2x GPU cost on this Mali comes from render.scale alone (aniso 0 vs 16:
0.3 ms), so texture bandwidth is a small share there. The upload side
(decode time and RAM/VRAM) is this change's surer gain; the phone numbers
in design.md say how much each side moves.

## What changes

- **Pack format v7** (toolkit `docs/formats/texture-pack.md`): entry flag
  bit 9 `XRTP_FLAG_ASTC`, the square footprint in bits 10-12 (4x4, 5x5,
  6x6, 8x8), payload = ASTC LDR blocks per level, RGBA channel order; sides
  need not be whole blocks. The texture-packs session (owner of the format)
  agreed on the bit and the separate slot (2026-12-04).
- **A separate slot, `textures.stock`** (config key, `RECOMP_TEXTURES_STOCK`):
  the stock transcode cache, an index of its own beside `textures.pack` and
  `textures.edits`, at the guest's own size only, answered only after the
  pack missed, untouched by the pack's switches, counted apart (its hits,
  of them by level 0, `nv2a_stats`). It shares the payload reads, the
  resident budget and the stale check.
- **GLES upload**: a hit uploads the blocks with `glCompressedTexSubImage2D`
  under ES 3.2 or `GL_KHR_texture_compression_astc_ldr` (new `astc` cap; the
  `floor` caps mask turns it off), at most the guest's level count; no
  ASTC, a signed or YUV stage, or a refused upload decode as before. D3D11
  and Metal take an ASTC entry in a pack as refused (guest texels).
- **CLI `xbr enhance textures stock`**: walks the game's file sources
  (`[enhance.textures]`), keys each DXT texture by level 0 (one-level files
  by their full hash; resized ones left out), decodes each level as the
  runtime does and encodes it with Arm's astcenc 5.7.1 (pinned by URL,
  sha256 and commit in `android/pins.json`, fetched into `third_party/` on
  first use; `--astcenc PATH` for one's own). Footprint `--astc` for mipped
  (scene) textures, `--astc-flat` for one-level ones (2D art, HUD, text);
  `--check` records each texture's error against the RGBA decode. Writes
  `dist/enhance/textures/textures.stock.xrtp` (not `*.pack`, which the menu lists as HD packs) and `textures-stock.toml`.
- **Guards**: the golden check fails a run whose stock cache loaded (ASTC is
  lossy); `layout.py` refuses `textures-stock.toml` (and already `*.pack`)
  in a repository; the manifest knows the key.

Opt-in, default off: unset, nothing is opened or logged and every backend is
as before. Game files and the derived cache stay on the owner's machine.

## Not in scope (follow-ups in TASKS)

- HD packs on GLES (gles-backend P6): needs the sampler's scale and level
  handling of Metal's `tex_upload_body`; the stock slot needs neither.
- ASTC on Metal (Apple GPUs have it; iOS/iPadOS builds could use the cache).
- Bundling the cache into the APK at `build android` time (today it is
  pushed to the app's files folder and named in config).
- Textures the game makes or rewrites at run time, P8 and cube maps.
