# Running programs without root

*Version française : [run-as-user.md](run-as-user.md).*

Programs built on `h75_runtime` (`c_*`, `example_runtime`) do not need root.
A regular user gets the same performance as root provided that:

1. it belongs to the right groups (device access);
2. it has real-time permissions (`rtprio`, `memlock`).

Setup applied on `rpi5hub75` on 2026-12-20 for user `francois`.

## 1. Device access: groups

| Device | Use | Group |
|---|---|---|
| `/dev/gpiomem0` | Pi 5 GPIO (`src/runtime.c`) | `gpio` |
| `/dev/pio0` | `--pio-oe` option (`src/pio_oe.c`) | `gpio` |
| `/dev/dri/renderD128` | GPU: shaders, video | `render` |
| `/dev/dri/card0` | GPU, fallback access | `video` |

`francois` was already in these three groups. For another user:

```bash
sudo usermod -aG gpio,render,video "$USER"   # then log in again
```

## 2. Real-time permissions: `/etc/security/limits.d/90-hub75.conf`

At startup, the scan thread (`src/gpio_rt.c`) requests:

- `SCHED_FIFO` priority 80 (`H75_GPIO_RT_DEFAULT_PRIO`): no preemption by
  kernel tasks on core 3;
- `mlockall()`: no page faults during the scan.

Without permissions, both fail without stopping the program, but the display
may stutter. Messages on stderr report it:

```
[hub75] notice: SCHED_FIFO(80) unavailable (...)
[hub75] notice: mlockall() unavailable (...)
```

File created (root, mode 644):

```
# HUB75 GPU matrix: real-time scanner without root (rpi-gpu-hub75-matrix).
# SCHED_FIFO (the scanner uses priority 80) and mlockall() for user francois.
# Applied by pam_limits at login (SSH, console). Re-login to take effect.
francois  -  rtprio   99
francois  -  memlock  unlimited
```

It is applied by `pam_limits` when a session opens (SSH and console, see
`/etc/pam.d/sshd` and `/etc/pam.d/login`), so you need to log in again.

Check:

```bash
ulimit -r   # 99        (before: 0)
ulimit -l   # unlimited (before: 8192)
```

Undo: `sudo rm /etc/security/limits.d/90-hub75.conf`, then log in again.

### systemd service

`pam_limits` does not apply to systemd services. For a service running as
`francois`, set the limits in the unit:

```ini
[Service]
User=francois
LimitRTPRIO=99
LimitMEMLOCK=infinity
ExecStart=/usr/bin/taskset -c 0-2 /path/to/program ...
```

## 3. Verification

Test run as `francois`, in GPIO mode:

```
$ taskset -c 0-2 ./c_solid_color --color navy -b 30 --seconds 2
[hub75] notice: SCHED_FIFO(80) active with RT throttling (950000/1000000 us); ...
Display: 64x64 | gpio | brightness=30/254 | color=0,0,128 (0x000080)
```

`SCHED_FIFO(80)` is active and there is no `mlockall() unavailable` message:
the setup works. The remaining message is about real-time throttling
(section 5), which affects root too.

## 4. What root still adds

Only the legacy API (`hub75_display_run` in `src/rpihub75.c`), when the
`HUB75_LEGACY_RT` environment variable is set:

- switching the CPU governor to `performance`;
- `sched_rt_runtime_us = -1` (disables real-time throttling);
- `SCHED_DEADLINE`, which requires `CAP_SYS_NICE` (the `rtprio` limit is not
  enough).

The `c_*` programs and `example_runtime` do not use this path.

Alternative to `limits.d`: `sudo setcap cap_sys_nice,cap_ipc_lock+ep <binary>`.
Less convenient: it must be redone after every build, and in secure mode glibc
ignores `LD_LIBRARY_PATH` and `$ORIGIN` rpaths, which can prevent
`librpihub75*.so` from loading.

## 5. System settings (not changed)

These settings apply to root and `francois` alike. Neither the runtime API nor
`configure-system.py` changes them.

- **Real-time throttling**: `/proc/sys/kernel/sched_rt_runtime_us` is
  `950000`. The kernel suspends real-time tasks for ~50 ms every second. The
  library reports it and recommends a pause between cycles:
  `example_runtime --frame-pause-us N` (the `c_*` programs do not have this
  option). Another option: raise the value via `/etc/sysctl.d/`.
- **Core 3 governor**: `ondemand`, so the frequency can vary. Set it at boot
  (systemd service, `cpufrequtils`, etc.).

Current state of the Pi: `isolcpus=3` and `nohz_full=3` are already in
`/proc/cmdline`.

## 6. CLion

The `rpi5hub75` toolchain connects as `francois` and deploys to
`/home/francois/dev/hub75/rpi-gpu-hub75-matrix`. Details, screenshots and
pitfalls met when switching from `root` to `francois`:
[clion-setup.en.md](clion-setup.en.md).

Real-time permissions also apply to programs launched by CLion, since it
goes through an SSH session (and therefore through `pam_limits`).
