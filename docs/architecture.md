# Architecture

DOONOS separates robot behavior from device I/O. Application code uses the
same typed interfaces in host tests and target builds; callback tables provide
the connection to the selected device and runtime layer.

## Layers

| Layer | Responsibility |
| --- | --- |
| Application | Construct devices, set goals, and compose robot behavior |
| Control | PID, feedforward, slew limiting, and debouncing |
| Hardware APIs | Motors, sensors, controller, radio, ADI, and triggers |
| Runtime | Periodic tasks, scheduler, timing, and yield callbacks |
| Tools | Simulation callbacks, telemetry capture, replay, and diagnostics |

Include `doonos.h` to use the public modules from one header.

## Callback-based I/O

Each hardware subsystem defines a callback table such as `MotorIO`,
`SensorIO`, `ThreeWireIO`, or `ControllerIO`. Install the table during
application setup, then use the typed wrapper:

```cpp compile
doonos::hardware::MotorIO io = {
    &device, configureMotor, writeMotorVoltage, readMotorPosition};
doonos::hardware::installMotorIO(&io);

doonos::hardware::Motor left(1, doonos::hardware::Gearset::green,
                             doonos::hardware::MotorType::standard_11w);
left.setVoltage(4000.0f);
```

The callback table owns platform-specific communication. The wrapper provides
port validation, configuration state, follower behavior, and status reporting.

## Scheduled updates

Objects that need periodic work implement `PeriodicTask`. Motors, servos,
sensors, solenoids, triggers, and telemetry protocols register with the
`Scheduler` as described by their constructors or registration methods. The
application can call `Scheduler::runOnce(dt)` directly or use
`runBackgroundLoop()` with runtime callbacks.

Each `runOnce` call gives registered tasks the same elapsed-time value. This
keeps controller calculations and input debouncing independent of a particular
hardware transport.

## Build workflow

The Makefile offers native tests through `make test` and ARM object
compilation through `make build`. The ARM build produces relocatable objects
under `out/arm/`; the application and platform layer determine how those
objects are linked and packaged.
