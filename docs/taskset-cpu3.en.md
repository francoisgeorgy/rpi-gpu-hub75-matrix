# Why `taskset -c 0-2`?

*Version française : [taskset-cpu3.md](taskset-cpu3.md).*

The examples are launched with `taskset -c 0-2` to reserve core 3 of the Pi 5
for the thread that drives the panels' GPIO.

## Why a dedicated core

A HUB75 panel has no frame memory. The Pi must scan the rows continuously
(RGB bits, clock, latch), thousands of times per second, with steady timing.
If that thread is interrupted, even briefly (scheduler, interrupt, another
thread on the same core), a row stays lit too long or too short: flicker,
brighter rows, unstable colours.

## How the project is organised

- The GPIO scan thread pins itself to core 3. This is enforced in the native
  code (`include/gpio_affinity.h`, details in
  `docs/design/GPIO_CPU3_PLAN.md`). If core 3 is not available, GPIO startup
  deliberately fails rather than scanning from another core.
- The other threads (GPU rendering, FFmpeg video decoding, pixel conversion)
  do not set their affinity: they inherit the process's affinity.
- `taskset -c 0-2` therefore starts the process on cores 0 to 2. All worker
  threads stay there, except the scan thread, which explicitly extends to
  core 3.

Without `taskset`, video decoding or rendering can run on core 3 and disturb
the scan.

## System-level complement: `bin/isolate_cpu3.sh`

`taskset` only controls where the launched program's threads run. The
`bin/isolate_cpu3.sh` script isolates core 3 at the system level:

- systemd places all services on cores 0 to 2;
- hardware interrupts are moved off core 3;
- Bluetooth is disabled.

The README and the design plan assume this isolation is already in place.
This script changes the Pi's system configuration: read it before running it.

## In CLion

A *CMake Application* configuration can go through `taskset`:

- **Target**: the target to build (e.g. `c_shader`), so that CLion builds
  before running.
- **Executable**: `/usr/bin/taskset`.
- **Program arguments**: `-c 0-2 <path of the binary on the Pi> <options>`,
  for example
  `-c 0-2 /home/francois/dev/hub75/rpi-gpu-hub75-matrix/cmake-build-release-rpi5hub75/c_shader -W 64 -H 64`.

The folder on the Pi is CLion's *Deployment path* (see
[clion-setup.en.md](clion-setup.en.md)).

Limitation: with this setup, the debugger attaches to `taskset`, not to the
program. To debug, run the target directly without `taskset`, or with
`--offscreen`.
