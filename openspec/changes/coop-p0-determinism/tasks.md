## 1. Speed (P0a)

- [x] 1.1 Build the current tree; clip2 record in the mode with `det_profile` on the Mac (Metal) and the PC (D3D11); flips per wall s, the wall split.
- [x] 1.2 Profile the dominant cost; fix or show the blocker; how lockstep avoids the serialisation.
- [x] 1.3 Real-time pacer if the mode runs faster than real time.

## 2. Cross-host identity (P0b)

- [x] 2.1 Same-host repeat (2 runs) on each host, then Mac vs PC; first differing poll.
- [x] 2.2 SSE estimates identical on every host in the mode.
- [x] 2.3 Portable math behind `RECOMP_PORTABLE_MATH`, with a ctest of bit-equal values.
- [x] 2.4 Float contraction off for the generated code; goldens.
- [x] 2.5 Chase each later divergence until the record matches end to end.
- [x] 2.6 A 2-player co-op record, same check.

## 3. Linux (pending the Linux/Proton boot)

- [x] 3.1 The same replay on the PC under the Linux/Proton host: the native Linux build (dxvk-native 3.1.1 D3D11, vkd3d-shader 2.1; needs DXVK_WSI_DRIVER=SDL3, as the package launcher sets) matches Mac Metal on clip2 (4439 polls) and on the 2P record (7801 polls, two runs).

## 4. Gate tool

- [x] 4.1 `<game> det replay|compare` (CLI `coop/det-replay`) over toolkit `tools/det/compare.py`: a command that replays a record with `state_hash` on a host and compares with a reference log, naming the first differing poll.

## 5. Gates

- [x] 5.1 Mac build, posix ctest 0 FAIL, cat pytest and ruff; the portable_math ctest on arm64 macOS and on x86-64 (glibc gcc on the PC's the Linux/Proton host boot; native Windows at its next boot), since its pinned bits are the cross-host contract.
- [ ] 5.2 Stock goldens BLiNX 2 (and BLiNX 1 if stock paths change) on Metal and D3D11 native; build-all for toolkit changes.
