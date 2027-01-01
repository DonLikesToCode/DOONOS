# Getting started

DOONOS projects use a single umbrella include for robot control APIs:

```cpp
#include "doonos.h"
```

The public interfaces live in the `doonos`, `doonos::control`,
`doonos::hardware`, `doonos::simulation`, and `doonos::telemetry` namespaces.

## Requirements

- A C++17 host compiler for native tests
- Clang with the ARM target used by the project Makefile for object builds
- GNU Make

## Build and test

From the repository root, run:

```sh
make test
make build
```

`make test` builds and runs the host test runner. `make build` compiles the
library and example into ARM relocatable object files under `out/arm/`.

## Write a control loop

Start with control math that does not depend on a device backend:

```cpp
const doonos::control::Gains gains =
    {2.0f, 0.0f, 0.1f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
doonos::control::PIDController controller(gains);
controller.setOutputRange(-12.0f, 12.0f);
controller.setTolerance(1.0f, 2.0f);

float output = 0.0f;
doonos::Status status =
    controller.calculate(90.0f, 20.0f, 0.010f, 0.0f, 0.0f, 0.0f,
                         &output);
```

For a motor or sensor, install its callback table before constructing and
using wrappers. The callbacks connect the public API to the application's
device and runtime layer:

```cpp compile
doonos::hardware::MotorIO motorIO = {
    &device, configureMotor, writeMotorVoltage, readMotorPosition};
doonos::Status status = doonos::hardware::installMotorIO(&motorIO);
```

## Build outputs

The Makefile provides host tests and ARM relocatable object builds. The ARM
target emits `.o` files; linking an executable image is a separate toolchain
step.

## Next steps

- Configure a [motor or servo](api/motors.md).
- Add [triggers and 3-wire devices](api/three-wire.md).
- Explore [sensor and controller APIs](api/sensors.md).
- Read about [runtime scheduling](api/runtime.md) and [simulation](api/telemetry.md).
