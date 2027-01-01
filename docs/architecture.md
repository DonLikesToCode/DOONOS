# architecture

## implementation layers

```text
application
  example_robot.cpp

frontend abstractions
  motor and motor groups
  PID and slew control
  3-wire devices
  smart sensors
  controller and trigger inputs

runtime
  periodic scheduler
  runtime hooks
  injectable I/O callback tables
```

### planned telemetry and tuning boundary

Telemetry recording/replay is implemented in `src/telemetry.cpp` and declared
by `include/doonos/telemetry.hpp` through `SerialIO`, `StorageIO`, `IO`,
`Sample`, and `Protocol`. `doonos.h` now includes the telemetry and simulation
headers.

The planned D1 line protocol is documented separately:

- `D1,S` records a PID sample.
- `D1,G` records all eight `doonos::control::Gains` fields.

This protocol can support deterministic host replay, but it is not a VEXos
serial adapter or proof of hardware behavior. Simulation does not introduce
path planning or navigation APIs.

## current implementation

### control math

`PIDController` supports gains, integral limits and zones, tolerance, output range, continuous inputs, and feed-forward terms exposed by `Gains`. `SlewRateLimiter` and `Debouncer` provide small reusable control primitives.

### scheduler

`Scheduler` stores up to 64 `PeriodicTask` instances. `runOnce(dt)` invokes each task and preserves the first error status. Objects register in constructors and unregister in destructors.

`runBackgroundLoop()` depends on `RuntimeHooks`. The application supplies `shouldRun` and `yieldToVexos` callbacks. These hooks do not create or validate VEXos bindings.

### injected I/O

The public headers define callback structures for:

- motor configuration, voltage, and position
- 3-wire reads and writes
- smart sensor reads and calibration
- controller axes, buttons, rumble, and connection status
- radio link connection status

Each table is installed with a process-local pointer. The wrappers perform validation and state management, but callback behavior is entirely supplied by the application or test code.

This is the implementation boundary: DOONOS frontend code is separate from a platform transport. It is not evidence of a VEXos binding.

### example robot

`example_robot.cpp` installs callback tables, creates motor and sensor objects, configures a servo target and limits, binds a solenoid toggle, and configures the runtime loop. It represents composition of the current APIs, not a Brain-ready program.

## build model

The Makefile:

- builds host tests with the host C++ compiler
- cross-compiles `.cpp` files to ARM relocatable `.o` objects
- has a guarded `upload` target for an externally supplied `.bin`

There is no `link.ld`, `startup.S`, CRT, ELF-to-flat-bin conversion, or final `.bin` output in the repository.

## firmware boundary

`include/doonos/vexos.hpp` defines a constant named `kJumpTableBase` at `0x037FC000`. It contains no lookup implementation or verified function call.

Community sources discuss this address and a jump-table loading model, but specific offsets, signatures, and firmware stability remain unverified. No DOONOS I/O implementation should depend on an offset until a documented firmware version is corroborated and hardware-tested.

## plans

Before an executable exists, DOONOS needs independently verified image entry, memory layout, startup contract, CRT behavior, and a versioned firmware ABI.

Only then can implementation progress to:

- concrete VEXos callback tables
- startup and linking
- flat image conversion
- safe transfer and run/stop tooling
- a V5 Brain validation matrix
