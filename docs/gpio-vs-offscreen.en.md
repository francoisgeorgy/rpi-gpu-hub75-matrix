# GPIO mode or `--offscreen`?

*Version française : [gpio-vs-offscreen.md](gpio-vs-offscreen.md).*

```
taskset -c 0-2 example_runtime [OPTIONS]      (Pi 5 GPIO output, default)
example_runtime --offscreen [OPTIONS]         (render offscreen, no GPIO)
```

These are not two ways of doing the same thing: only GPIO mode lights the
panels.

## Use

- **GPIO mode** (`taskset -c 0-2 ...`, default): real use. This is the
  recommended mode as soon as panels are connected. See
  [taskset-cpu3.en.md](taskset-cpu3.en.md) for the role of `taskset`.
- **`--offscreen`**: renders frames without sending anything to the panels.
  Meant for development: testing a shader or text without panels, generating
  a preview with `--dump-png`, running tests, checking that a program starts
  without any risk of touching the GPIO.

## Performance

Offscreen shows a higher FPS, but that number says nothing about performance
on the panels. In `src/runtime.c`, offscreen mode skips a large part of the
work:

- **No GPIO scan thread**: `gpio_main` is not started and `physical_open` is
  not called.
- **No frame conversion for the panels**: the consumer thread only copies the
  frame (`memcpy` into `r->latest`), without BCM encoding or mapping to rows
  and bit planes.
- **Different GPU rendering**: the 10-bit `rgb10a2` format is only used
  outside offscreen mode.

The Makefile confirms it (`bench-weighted-spatial` target): "Measures the real
encoder, unlike offscreen runtime FPS (which skips mapping)". And
`examples/README-runtime.md`: "Offscreen tests do not validate physical
output".

## In practice

1. Develop a shader or an animation in `--offscreen` with `--dump-png`: fast
   and risk-free.
2. Judge smoothness and the real rendering in GPIO mode with
   `taskset -c 0-2`, in the Release profile.
3. Measure only the encoding cost with `make bench-weighted-spatial` (no
   equivalent in `CMakeLists.txt`).
