# Tasks

- [x] Toolkit: merged index with an edit pack in `nv2a_tex_pack.c` (D1-D4),
      `textures.edits` key, recomp_env row, log lines (startup and the
      menu picker's live load), docs (`texture-pack.md` "Edit pack",
      `config.md`, `reset-statics.md`)
- [x] Toolkit ctest: `tests/tex_pack` (`edits` case), `tests/enhance_cfg`
      (`test_tex_pack_edits_key`)
- [x] CLI: `enhance textures repack --edits`, record, golden key, publish
      refusal of the records, docs, CHANGELOG, pytest
- [x] End to end: a CLI-written edit pack over a CLI-written base, loaded by
      the toolkit reader (edited entry from the edit file at its new size,
      the rest from the base)
- [x] Gates: Mac build, POSIX ctests (0 FAIL after the reset-statics rows),
      CLI pytest and ruff, cat pytest and ruff
- [x] Goldens: BLiNX 2 on Metal (Mac) and D3D11 (PC, native Windows), all
      three scenarios pass, stock (`textures.pack=none`, no edits line)
- [x] Follow-ups: package carrying an edit pack; a menu picker for it (filed as the tracker item)
