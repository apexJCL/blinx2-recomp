# Tasks

- [x] Profile the walker: Mac `sample` of the 1-3 replay (heavy window),
      `pb_cost` per stage, `pb_mlog` method classes of flip 1750
- [x] Toolkit: `nv2a_pb_exec_run` (nv2a_pb_exec.c), the walk's run call
      (nv2a_pb_scan.c), `vsh_method` window order, statics to file scope
      and their reset-statics rows
- [x] ctest `pb_xf_run`: word by word against the walk, nine cases, plus
      the run's refusals; a mutation check fails it
- [x] Gates: Mac build, `tests/posix_ctest.sh build/posix-ctest` 0 FAIL
      (170 pass, 18 n/a, 4 host skips)
- [x] Goldens: BLiNX 2 on PC D3D11 and on Metal (attract, stage1, story
      pass); BLiNX 1 has no golden.json: the 1-3 replay ends at flip 1892
      on both arms, PC `present: 0/1892 flips mismatched`
- [x] A/B: BLiNX 1 and Auto Modellista, stock flips/s not down (AM race
      route 59.9/s both arms, decode 2.14 to 1.89 ms; BLiNX 1 30 fps both)
- [x] `TOOLKIT=<wt> sh notes/build-all.sh`: 4/4 (BLiNX 2 with
      `CLI=xboxrecomp-cli`: cat main's v0.22.0 pin rejects
      `enhance.hud.font_gap`)
- [x] Walker ms per flip before and after on the 1-3 replay, stock and
      enhanced: Mac, PC, then the Deck (orchestrator slot); numbers on
- [x] Findings for the tracker items on their items (posted by the
      orchestrator; the Metal occlusion settle spin is the tracker item)
