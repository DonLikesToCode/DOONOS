# DOONOS

DOONOS is a modular C++ library for VEX V5 robot control. It provides control
math, typed device APIs, a periodic scheduler, callback-based simulation, and
telemetry capture and replay.

Browse the [DOONOS User Guide and API Reference](https://donlikestocode.github.io/DOONOS/)
or start with the [Getting started guide](docs/getting-started.md).

## Build

```sh
make test
make build
```

`make test` runs the host test suite. `make build` compiles ARM relocatable
object files into `out/arm/`.

## Project layout

- `include/doonos.h` is the public umbrella header.
- `include/doonos/` contains control, hardware, runtime, simulation, and
  telemetry APIs.
- `src/` contains the C++ implementations.
- `docs/` contains the user guide and API reference.

# TODOS

- Add brain emulator
- Add more motor archetypes
- Test VS Code extension and verify compatability with VEX V5 Brain