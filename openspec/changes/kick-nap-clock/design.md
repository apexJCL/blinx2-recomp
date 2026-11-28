# Design and results

## Method

- **Host:** the Linux/Proton host, Ryzen 7 3700X, acpi-cpufreq with schedutil, tuned
  `balanced-bench host`.
- **Build:** Proton D3D11, exe `d6de29d0a893` (toolkit `ITEM/clock-wait`).
- **Run:** `blinx2 bench pacing --scen stage1 --runs 4`, alternating A and B.
  - A = `RECOMP_FLIP_LOG=1`.
  - B = A + `RECOMP_DEBUG=kick_nap=<arm>`.
- **Figures:** the `[PB-PERF]` means over flips 1500-3000 (ms a flip), the
  median of 4 runs.
- **Clock:** `notes/ITEM/clock.py` samples the `nv2a-ack` thread once a
  second through perf_event_open. It reads cycles:u over task-clock, which
  is the effective clock while the thread is on core. aperf/mperf through
  turbostat needs the MSR device, which needs root.

## Results

| arm | walk | draw | decode | settle | pacing p95 | flips/s | process CPU | walker on-core | requested P-state |
|---|---|---|---|---|---|---|---|---|---|
| stock (`delay`) | 14.1-14.7 | 4.1-4.2 | 4.8-5.0 | 4.5-5.0 | 33.45 | 30.00 | 165% | ~490 ms/s | ~2480 MHz |
| `spin` | 11.33 | 2.89 | 2.83 | 5.27 | 33.38 | 30.00 | 320% | 1000 ms/s | 4161 MHz |
| `yield` | 11.51 | 2.88 | 2.85 | 5.42 | 33.38 | 30.00 | 320% | 1000 ms/s | ~4130 MHz |
| `spindelay` (500 us) | 14.38 | 4.10 | 4.66 | 4.97 | 33.42 | 30.00 | 167% | 509 ms/s | 2618 MHz |

The stock row gives the range over the three A sets, one per arm.

- **Cost figures include the kick observer.** Both arms ran with
  `RECOMP_FLIP_LOG=1`, which starts the `nv2a-kick` observer thread. Up to
  toolkit `d2f03fb6` it napped through the same global mode as the walker,
  so under `spin` and `yield` it spun too. The process CPU rise (+1.55
  cores here, +1.6 on the Deck) and the Deck's power, temperature and fan
  rises are the walker plus that thread. The walker alone adds about half a
  core (on-core 490 to 1000 ms/s here, 380 to 997 ms/s on the Deck).
  From `d1bb0ec3` the observer always naps cold, so a rerun would show the
  walker's cost alone. The walk, draw and decode figures are unaffected.

- **Effective clock:**
  - stock: 1890 MHz;
  - spin: 4013 MHz.
  - yield's cycles:u figure leaves out the kernel time in `sched_yield`, so
    its requested P-state is the better measure for that arm.
- **The clock is a lever.** With the walker's core held up:
  - decode falls 42%;
  - draw falls 30%;
  - walk falls 22%.
  The 2.83 ms decode is still about 4x the Mac's 0.7 ms. The rest is Wine
  and the 3700X itself, not the governor.
- **yield is spin under Wine.** On a host with idle cores `SwitchToThread`
  returns at once. It gives the same gain at the same cost: one more full
  core.
- **spindelay at 500 us does not move schedutil.** The walker sleeps one
  ~20 ms stretch a flip. A short spin after work barely raises the
  requested P-state (2480 to 2618 MHz). Decode gains 3%, within the noise.
- **Pacing does not change.** At the 30 flips/s cap, stage1 is already
  paced: p95 and flips/s are the same in every arm. The faster walk only
  turns into idle time.

## Results (Steam Deck)

- **Build:** stage1, D3D11 Proton, exe `d6de29d0a893`.
- **Governor:** `powersave` on amd-pstate-epp.
- **Display:** off (backlight 0 and DPMS off).
- **Runs:** 4 an arm, flips 1500-3000.
- **Sensors:** APU power from the amdgpu hwmon `power1_input` / `power1_average`. On AC the battery reports no current, so it can't give a figure.

| arm | walk | draw | decode | pacing p95 | p95-p5 | flips/s | process CPU | walker on-core | requested P-state | APU power | CPU / GPU temp | fan |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| stock | 8.97 | 3.26 | 3.98 | 33.58 | 0.48 | 30.00 | 170% | 380 ms/s | 3399 MHz | 9.9 W | 67.7 / 59.8 °C | 3346 rpm |
| `spin` | 8.84 | 3.25 | 3.83 | 33.41 | 0.15 | 30.00 | 330% | 997 ms/s | 3499 MHz | 10.7 W | 69.9 / 60.2 °C | 3809 rpm |

- **The governor is not the lever on the Deck.** amd-pstate-epp already requests about 3.4 GHz under stock, and spin cuts decode by only 4%.
- **Cost:** spin adds 0.8 W of APU power (+8%), 2 °C on the CPU and 460 rpm of fan.
- **Gain:** a tighter flip interval (p95-p5 0.48 to 0.15 ms), which is not worth the power on a handheld.

## Recommendation

- **Keep the default.** That is `delay` under Wine and POSIX, `hybrid` on
  native Windows. A spinning or yielding wait buys walker time that the
  30 fps game does not use, at the cost of a full core. On the Deck that
  core costs battery and heat.
- **Keep `yield` and `spindelay` as opt-in debug arms.** They are the tool
  for re-measuring when the walker budget matters, as with 60 fps.
  
- **Look at the governor first.** If a host's clock-down ever costs frames,
  the fix there is the host governor or tuned profile, which the governor
  A/B measures. It is not a spin in the game.

## Governor A/B

- **Profile:** tuned `throughput-performance-bench host`, run on 2026-11-13.
- **Build:** exe `1e35046abdcf`. That is this branch rebased, so
  it has the buffered stdio the `balanced` runs (`d6de29d0a893`) lacked.
  Decode and process CPU are not strictly comparable across the two builds.
- **Arms:** both arms ran **stock**. `runs/ITEM-bench/pacing-bz-perf.log`
  has A = B = `RECOMP_FLIP_LOG=1`, and every run's startup line reads
  `nap delay (wine)`. **`spin` under the performance profile was not
  measured.**

| arm | walk | draw | decode | settle | pacing p95 | flips/s | process CPU | walker on-core | effective clock | requested P-state |
|---|---|---|---|---|---|---|---|---|---|---|
| stock (A) | 9.88 | 2.87 | 2.23 | 4.80 | 33.47 | 30.00 | 144% | 342 ms/s | 3611 MHz | 4190 MHz |
| stock (B) | 9.98 | 2.87 | 2.23 | 4.84 | 33.47 | 30.00 | 144% | 344 ms/s | 3602 MHz | 4185 MHz |

Clock from `runs/ITEM-bench/clock-bz-perf.txt`.

- **Against `balanced`:**
  - under `balanced`, `spin` took the walk from 14.6 to 11.3 ms and the
    effective clock from 1.9 to 4.0 GHz;
  - under `throughput-performance`, stock walks in 9.9 ms at 3.6 GHz,
    with no spin and a third of a core on the walker.
- **The gain is host power policy.** The profile gives the clock that the
  spin bought, and more, without burning a core in the game. Keep
  `spin`, `yield` and `spindelay` opt-in.
