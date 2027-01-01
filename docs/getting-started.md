# getting started

## prerequisites

The host-side code currently requires a C++17 compiler. The Makefile uses `c++` through `CXX` for host tests.

ARM object builds require a Clang target configured with `ARM_CXX`. The repository does not include a linker script or startup implementation.

## build host tests

From `DOONOS-dev`:

```sh
make host-test
```

This builds and runs the PID, motor, 3-wire, and sensor test executables under `out/`.

## build ARM objects

```sh
make arm-objects
```

The default target compiles the source files and `example_robot.cpp` as ARM relocatable `.o` files under `out/arm/`. This step does not link them or produce a final `.bin`.

The C++ sources are also relocatable to the host for tests. No source is directly evidence that VEXos will load or execute it.

## use injectable I/O

Include the umbrella header:

```cpp
#include "doonos.h"
```

Before constructing or using hardware wrappers, install the relevant I/O tables. For example, motors require `MotorIO`, 3-wire devices require `ThreeWireIO`, and smart sensors require `SensorIO`.

The callbacks are owned by the application. DOONOS does not yet provide a concrete VEXos implementation for those tables.

## example

`example_robot.cpp` demonstrates an application flow:

1. install motor, 3-wire, sensor, controller, and radio callback tables
2. construct motors and other wrappers
3. configure controllers and sensors
4. configure runtime hooks
5. call `runBackgroundLoop()`

`runBackgroundLoop()` is a generic cooperative loop driven by application hooks. It is not an automatic VEXos loop or a verified firmware entry point.

## deployment boundary

Do not use `make upload` or a supplied binary until a valid DOONOS image and ABI have been verified on hardware. The target intentionally refuses upload unless `DOONOS_ABI_VALIDATED=1`, `BIN` exists, and `SLOT` is 1–8. These checks do not themselves validate the image or ABI.

## telemetry and tuning

Telemetry is implemented in `src/telemetry.cpp` and declared in
`include/doonos/telemetry.hpp`. Host simulation is implemented in
`src/simulation.cpp`. Both are host-side and callback-based; no dedicated tests
are present.
The D1,S sample and D1,G gain records are documented in
[Telemetry and replay](TELEMETRY.md) and
[PID tuning, simulation, and diagnostics](TUNING-SIMULATION.md).

Those plans do not add an SD-card adapter, serial protocol, VEXos adapter,
trajectory planner, or path-planning API.

## VS Code extension tests

The extension's host-side tests cover OS-specific serial path candidates,
D1,S/D1,G validation and scaling, slot status, compiler diagnostics, the guarded
upload invocation, and generated project files. Run them with:

```sh
cd vscode-extension
npm install
npm test
npm run check
```

These tests use mocks and local files; they do not identify a Brain, verify a
serial protocol, validate the firmware ABI, or test an upload on hardware. The
project Makefile build produces relocatable object files, not a `.bin` image.
