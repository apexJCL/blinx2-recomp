## Context

`build.upscalers_of` turns each picked entry's `upscaler` name into an
upscaler (`by_name`, then `identity()`) before a texture is read, so a missing
tool or a plugin of another contract costs nothing. Any `UpscalerError` there
refused the build. `textures_cfg._merge_local` lays the local file's
`[upscaler.*]` tables over the tracked ones before validation, so cat's
tracked `[upscaler.portrait] preset = "torch"` validates on any machine; the
missing piece shows only at the build: the plugin is not on `PATH`, or the
plugin is but no local table names `model`.

The ticket offered two shapes: a `fallback` key on an upscaler table or a
rule, or falling back to the entry's class upscaler.

## Decisions

1. **Fall back to the class's upscaler, with no new config key.** The class
   upscaler is what the entry would use with no rule, and it is what
   `class_defaults` sized the scale from (a CNN class gets
   `clamp(render_scale, 2, 3)`, a built-in 2), so the entry stays at a scale
   its fallback was meant for. A `fallback = "lanczos"` key would make every
   game repeat what its class table already says, and a player's wizard build
   would still depend on the game author remembering it.
2. **Only "not here" falls back.** `UpscalerMissing(UpscalerError)` is raised
   where the machine lacks something: `command.from_config` when the tool is
   not found, `Command.denoise_model` when the twin file is not there, and a
   new `Command.ready()` (a no-op on the base class, called by
   `upscalers_of` after `identity()`) when the template takes `{model}` and
   none is named, or a model path is not there. A bare model name is the
   tool's to look up and is not checked. Everything else (another plugin
   contract, a bad parameter, a scale the upscaler cannot reach, a service
   error) is something here that is wrong, and still refuses, since falling
   back would hide it from the owner.
3. **The class's own upscaler never falls back.** `classes.treatment` notes
   the upscaler before the rules run; when a rule changes it, the treatment
   gets `class_upscaler`. An entry with no `class_upscaler` whose upscaler is
   missing is refused as before, and so is one whose class upscaler is missing
   too. An upscaler no table names at all is a typo, refused by config
   validation before the build.
4. **`--no-fallback`** on `build` refuses any missing upscaler: the owner who
   asks for the CNN gets it or nothing. The wizard's build
   (`package --texture-preset`) falls back.
5. **The treatment says what ran.** A fallen-back entry's treatment is a copy
   with `upscaler = <class's>` and `fell_back = <rule's>`, and the build uses
   that copy from then on (input key, summary, record). So the input key's
   `entries` digest and the `tools` digest differ from the build that had the
   tool, and a fallen-back pack is never kept as current where the tool is
   installed, nor the real one where it is not. `class_upscaler` is left out
   of the input key: it says what a fallback would be, not what ran. In the
   key, editing a class's upscaler would rebuild the entries whose rule
   upscaler ran, which that edit never touched. (A CLI change rebuilds every
   pack anyway, through `incr.tree_input`.)
6. **The record names the entries.** `fell_back = N` sits beside
   `wrap_defaulted` at the top, and each fallen-back `[[entry]]` gets
   `fell_back_from = "NAME"`. Only the upscalers that ran get an
   `[upscaler.NAME]` table, so a pack whose CNN entries all fell back reads
   as reproducible as its built-ins. The reason (which may hold a path) goes
   to the summary only, never the record.
7. **`dering`, `edges`, `scale` and `tone` stay.** Only the upscaler changes;
   the scale is checked against the fallback's scales as any other.

## Risks

- A mistyped `path =` for the tool in the local file reads as the tool not
  installed, and its entries fall back. The summary names the path it looked
  at, and `--no-fallback` makes it an error.

- An owner who installed the plugin but mistyped the local model path gets a
  Lanczos pack and a summary line, not an error. The line names the path,
  and `--no-fallback` makes it an error.
- A rule upscaler served over HTTP (`url`) does not fall back when the
  service is down: that is a run-time error, not a missing install. Revisit
  if a game's tracked config names one.
