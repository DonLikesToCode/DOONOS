# PID tuning, simulation, and diagnostics

## PID tuning protocol

PID tuning is not a public VEXos or serial protocol. The declared
and implemented `telemetry::Protocol` supplies callback-backed serial/storage
boundaries, while the host tuning workflow uses D1,G gain records and D1,S
sample records described in [Telemetry and replay](TELEMETRY.md). No dedicated
telemetry or simulation tests are present, and no VEXos backend or Brain
validation exists.

A tuning application may:

1. Start from a complete `doonos::control::Gains` aggregate.
2. Validate it by constructing `PIDController` or calling `setGains`.
3. Run host simulation or replay and inspect D1,S samples.
4. Send a D1,G record only after the caller has accepted a gain set.
5. Apply gains through `PIDController::setGains`,
   `ServoMotor::setControllerGains`, or construct a new controller.

This protocol is application-level. `Protocol::poll()` accepts D1,G lines
through an application-supplied `SerialIO::read` callback and applies gains to
an attached `ServoMotor`. It does not provide a concrete serial, Brain, or
remote-memory transport.
`PIDController::calculate` requires finite setpoint, measurement, positive dt,
velocity, acceleration, gravity, and finite gains. Configuration must also
respect output range, integral zone and limit, tolerance, and continuous-input
constraints.

`PIDController::gains()` and `ServoMotor::controllerGains()` expose the current
gains. `ServoMotor::measuredPosition()` exposes the most recent position read
made by the servo. These accessors support capture and diagnostics but do not
prove hardware state.

Do not use tuning lines to drive motors without a test backend and safe stop
behavior. No concrete VEXos motor callback or hardware watchdog exists.

## host simulation

Host simulation may compose existing classes and callback tables:

- provide `MotorIO`, `SensorIO`, or another callback implementation that models
  state rather than hardware;
- call `PIDController::calculate` or `ServoMotor::periodicUpdate`;
- compare output and setpoint state;
- use replay D1,S records as deterministic inputs.

`simulation::Simulation` provides injected `MotorIO`, `SensorIO`, and
`ThreeWireIO` callback tables backed by in-process simulated state. It can set
and read motor positions and voltages, sensor values, digital and analog inputs,
and encoder counts, and advance state with `step`.

Read-only callback diagnostics are available through
`diagnoseMotorIO`, `diagnoseSensorIO`, `diagnoseThreeWireIO`, and `diagnoseIO`.
`DiagnosticReport::ok()` and `safeForHardwareReadOnly()` summarize callback
coverage without performing hardware writes or calibration.

The callback tables are already the implementation boundary: callback behavior
is supplied by the application or tests. A simulation callback has no VEXos
meaning. The host test suite is evidence for callback routing and control math
only, not for actuator or sensor performance.

Simulation can determine that an implementation handles a record, a status
value, or a gain set consistently. It cannot verify real-time scheduling,
hardware voltage, sensor calibration, VEXos firmware, or mechanical safety.

The Makefile currently adds telemetry and simulation sources to ARM object
build output, but it does not link or produce a `.bin`. It does not create
`link.ld`, `startup.S`, or a VEXos executable image.

## diagnostics

There are two separate diagnostics layers:

1. C++ `doonos::Status` values from public operations.
2. VS Code build diagnostics parsed from compiler output.

Status values are `ok`, `invalid_argument`, `not_configured`, `unsupported`,
`capacity_exceeded`, and `device_error`. Callers must test the exact result
from each declaration instead of assuming callback or hardware success.

The extension's build command currently parses compiler errors, warnings, and
notes into VS Code diagnostics and writes build output to an Output Channel.
This is source/build feedback, not telemetry and not hardware confirmation.

## explicit non-goals

This documentation does not add path planning, trajectory optimization,
autonomous route planning, odometry control, or a navigation API. Existing
declarations do not implement those features. Future work must use separate
approved designs and must not be inferred from GPS or vision sensor wrappers.
