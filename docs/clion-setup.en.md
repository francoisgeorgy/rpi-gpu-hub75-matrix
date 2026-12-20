# CLion setup for the Pi 5 (`rpi5hub75`)

*Version française : [clion-setup.md](clion-setup.md).*

The project is edited on the Mac and built, run and debugged on the Pi 5
(`rpi5hub75`) through a CLion SSH toolchain. Setup validated on 2026-12-20
(CLion 2026.3).

Summary:

| Item | Value |
|---|---|
| Toolchain | `rpi5hub75`, SSH `francois@rpi5hub75:22` (key `~/.ssh/id_rsa`) |
| CMake profiles | `Debug-rpi5hub75`, `Release-rpi5hub75` |
| Local folder | `/Users/francois/dev/hub75/rpi-gpu-hub75-matrix` |
| Folder on the Pi | `/home/francois/dev/hub75/rpi-gpu-hub75-matrix` |
| Debugger | `GDB` profile (the Pi's gdb 16.3) |
| Project type | CMake only (not Makefile) |

The permissions needed to run as `francois` instead of root are described in
[run-as-user.en.md](run-as-user.en.md).

## 1. `rpi5hub75` toolchain

**Settings > Build, Execution, Deployment > Toolchains**

![rpi5hub75 toolchain](images/clion/toolchain-rpi5hub75.png)

- **Credentials**: `francois@rpi5hub75:22`, key authentication. Do not use
  `root` (see [run-as-user.en.md](run-as-user.en.md)).
- **CMake**: *Remote Host CMake* (3.31.6 on the Pi).
- **Build Tool / compilers**: detected on the Pi (`gmake`, `cc` = GCC 14).
- **Debugger**: *Remote Host GDB* (16.3). This field is deprecated in favour
  of *Debug Profiles* (section 5); the yellow warning can be ignored.

CLion's MCP tools cannot modify an SSH toolchain: these settings are changed
by hand.

## 2. CMake profiles

**Settings > Build, Execution, Deployment > CMake**

![Debug-rpi5hub75 profile](images/clion/cmake-profile-debug.png)

![Release-rpi5hub75 profile](images/clion/cmake-profile-release.png)

| Profile | Build type | Toolchain | Build directory | Libraries |
|---|---|---|---|---|
| `Debug-rpi5hub75` | Debug | `rpi5hub75` | `cmake-build-debug-rpi5hub75` | `librpihub75_dbg.so`, `-O0 -g` |
| `Release-rpi5hub75` | Release | `rpi5hub75` | `cmake-build-release-rpi5hub75` | `librpihub75.so`, `-O3 -ffast-math` |

- Debug for the debugger, Release to judge how smooth the display is.
- HAT pinout options (if needed) go in **CMake options**: `-DADA_HAT=1` or
  `-DHZELLER=1`.
- The local `Debug` profile (`Default` toolchain, macOS) was removed:
  configuration fails on the Mac (no GLES/GBM/EGL).

## 3. Deployment

**Settings > Build, Execution, Deployment > Deployment**, server
`rpi5hub75`, **Mappings** tab

![Deployment mappings](images/clion/deployment-mappings.png)

- **Local path**: `/Users/francois/dev/hub75/rpi-gpu-hub75-matrix`
- **Deployment path**: `/home/francois/dev/hub75/rpi-gpu-hub75-matrix`
  (same tree as on the Mac). Relative to the *Root path* in the *Connection*
  tab, which is `/`.
- **Web path**: empty. The "Web path is not specified" warning does not
  matter (it is for web development).
- **Excluded Paths**: keep `cmake-build-*`.

CLion copies the sources to the Pi on every change and on CMake reload. If a
build seems to compile an old version of a file:
**Tools > Deployment > Upload to rpi5hub75**.

### Pitfalls encountered

- **One folder per project**: each CLion project must deploy to its own
  folder on the Pi. An older project with the same name
  (`~/dev/projects/led-panel/rpi-gpu-hub75-matrix`) was deploying to
  `/home/francois/dev/rpi-gpu-hub75-matrix` at the same time as this one:
  each overwrote the other's files and CMake built the wrong
  `CMakeLists.txt`.
- **`/tmp/tmp.XXXX`**: the folder CLion suggests by default lives in `/tmp`
  (tmpfs, wiped on reboot) and belongs to the SSH user of the moment. After
  switching from `root` to `francois`, the old folder becomes inaccessible:
  the *Deployment path* must be changed.

## 4. CMake-only project

The repository also contains a `Makefile`. If CLion links the project to both
CMake and the Makefile:

- it creates about fifty "Native Application" configurations (`all`,
  `install`, `test-*`...) tied to the `Default` toolchain;
- the CMake profile selector in the top bar gets stuck.

Fix (with CLion closed, otherwise it rewrites the files):

- `.idea/misc.xml`: remove the `MakefileSettings` and `MakefileWorkspace`
  components (keep `CMakeWorkspace`);
- `.idea/workspace.xml`: remove `MakefileLocalSettings` and the
  `CLionNativeAppRunConfigurationType` configurations.

When reopening, decline the offer to load the Makefile project.

## 5. Debug profile

**Settings > Build, Execution, Deployment > Debugger > Debug Profiles**

![Debug Profiles](images/clion/debug-profiles.png)

- **`GDB`** profile, GDB type, **Executable** empty (*Auto-detected GDB*):
  with the remote toolchain, CLion uses the Pi's gdb (`/usr/bin/gdb`, 16.3).
  If that fails, set `/usr/bin/gdb` explicitly.
- **Available for all projects** checked: the profile is stored in CLion's
  global settings
  (`~/Library/Application Support/JetBrains/CLion2026.3/options/mac/debug-profiles.xml`)
  and appears in every project. Uncheck it to limit it to this project.
- **LLDB** shows "Not compatible": expected, the target is Linux/ARM through
  remote gdb.

### `arm-none-eabi-gdb`: do not use it here

This profile pointed to `/opt/homebrew/bin/arm-none-eabi-gdb`, the Mac's
debugger for microcontrollers (Pico). It cannot debug a Linux program on the
Pi. It was defined in `.idea/debug-profiles.local.json`, a file specific to
this project: removing it here does not affect the Pico projects, which each
have their own profile in their own `.idea` (for example "Pico ARM GDB" in
`euroscope75-pico`).

## 6. Toolbar

![Profile selection](images/clion/toolbar-profiles.png)

Expected selection: **`Debug-rpi5hub75 | GDB`** (or `Release-rpi5hub75`),
then the configuration to run (`c_pixel_buffer`, `c_solid_color`,
`c_shader`, `c_video`, `example_runtime`).

The `rpihub75*` entries in the configuration list are libraries, not
programs: they cannot be run and can be removed from the list.

## 7. Run configurations

In **Run > Edit Configurations...**, for each program:

- **Program arguments**: the panel geometry, for example
  `-W 128 -H 64 --panel-width 64 --panel-height 64`. Add `--offscreen` to
  test without GPIO.
- **Working directory**: `$ProjectFileDir$`. `c_shader`, `c_video` and
  `example_runtime` open `assets/...` and `shaders/...` with relative paths.
  The build directory also works (symlinks created by CMake).
- **Run with root privileges**: unchecked.

### `taskset`

In GPIO mode, programs must be launched with `taskset -c 0-2` (see
[taskset-cpu3.en.md](taskset-cpu3.en.md)). To include it in a
configuration:

- **Target**: the target (so that CLion builds before running);
- **Executable**: `/usr/bin/taskset`;
- **Program arguments**: `-c 0-2 <binary> <options>`, for example
  `-c 0-2 /home/francois/dev/hub75/rpi-gpu-hub75-matrix/cmake-build-release-rpi5hub75/c_solid_color --color red`.

With this setup, the debugger attaches to `taskset`, not to the program: to
debug, run the target directly.

## 8. Checking the debugger

1. Profile `Debug-rpi5hub75 | GDB`, configuration `c_solid_color`, arguments
   `--offscreen --color red`.
2. Breakpoint in `parse_color()` (`examples/c_solid_color.c`).
3. **Debug**: execution should stop and show the variables.

In GPIO mode, pausing in the debugger also stops the panel scan: the image
freezes, often on a single very bright row. Prefer `--offscreen` or short
breakpoints.

## 9. State of the Pi

Cleaned up on 2026-12-20: the only thing left from this project is
`/home/francois/dev/hub75/rpi-gpu-hub75-matrix`. Removed:

- the old CLion deployment folders (`/tmp/tmp.*`,
  `/home/francois/dev/rpi-gpu-hub75-matrix`, `/root/tmp/*` from the
  `euroscope75-pi` project);
- the `~/rpi-gpu-hub75-matrix.origin` clone (upstream `877d90c`, Nov. 2025);
- the old `sudo make install` installation:
  `/usr/local/lib/librpihub75*.so` and `/usr/local/include/rpihub75/`.

Programs built with CMake need no system installation: they load the
libraries from their build directory (rpath).
