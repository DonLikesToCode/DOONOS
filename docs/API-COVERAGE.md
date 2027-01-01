# VEX V5 API coverage

This is an implementation inventory, not a hardware support claim. The current
device-facing classes use injectable I/O callbacks; there is no concrete VEXos
ABI adapter and none of these interfaces has been tested on a Brain. VEXcode's
C++ class documentation does not establish the exact jump-table signature,
offset, or behavior needed for a standalone runtime.

| Area | VEX-documented capability to investigate | DOONOS status / boundary |
| --- | --- | --- |
| Smart motors | Motor, MotorGroup, ServoMotor, configuration, followers | Frontend implemented with injectable MotorIO; no VEXos binding or Brain test. |
| Smart Port sensors | Inertial, Rotation, Distance, Optical, GPS, and Vision wrappers | Frontend implemented with injectable SensorIO; no VEXos binding or Brain test. |
| Controller | Primary/partner axes, buttons, rumble, and connection status | Frontend implemented with injectable ControllerIO; no VEXos binding or Brain test. |
| Brain | Touchscreen, timing, battery information, and SD card | Not implemented. |
| 3-Wire I/O | Digital/analog input, digital output, limit switch, encoder, solenoid toggle | Frontend implemented with injectable ThreeWireIO; no VEXos binding or Brain test. A digital output is not evidence of a safe or supported solenoid driver. |
| Pneumatics | VEX documents a CTE Workcell Pneumatic Solenoid API | Not implemented. The generic 3-Wire Solenoid wrapper does not establish CTE or generic pneumatic support. |
| Telemetry/replay | Capture and replay PID samples | Implemented in `src/telemetry.cpp` with callback I/O, RAM replay capped at 128 records, storage replay, and D1,G polling. No concrete VEXos serial/SD adapter or Brain test exists. |
| PID tuning | Tune gains against simulation or replay | `Gains`, gain accessors/setters, ServoMotor gain accessors, and D1,G polling are implemented. No concrete tuning transport or Brain validation exists. |
| Simulation | Injected callback-backed device state and diagnostics | `Simulation` exposes MotorIO, SensorIO, and ThreeWireIO tables plus read-only diagnostic helpers. It is host-model behavior, not VEXos hardware support. |
| Diagnostics | Build and source diagnostics | VS Code parses compiler output; callback diagnostics are available through the simulation API. No hardware or telemetry diagnostic transport is implemented. |

Before an item can be marked supported:

1. Record the source and exact ABI signature/offset, with a VEXos/API version
   boundary and corroborating evidence.
2. Add a typed wrapper with input validation and explicit errors.
3. Test on a Brain with the matching firmware and a representative device,
   including safe stop/disconnect behavior where applicable.
4. Record the tested Brain/VEXos version and known limitations here.

## References

- [VEX V5 C++ API reference](https://api.vex.com/v5/home/cpp/index.html)
- [Smart Port devices](https://api.vex.com/v5/home/cpp/Smart_Port_Devices/index.html)
- [Motors and motor controllers](https://api.vex.com/v5/home/cpp/Motors_and_MotorControllers/index.html)
- [Brain](https://api.vex.com/v5/home/cpp/Brain/index.html)
- [Controller](https://api.vex.com/v5/home/cpp/Controller/index.html)
- [3-Wire devices](https://api.vex.com/v5/home/cpp/3-Wire_Devices/index.html)
- [CTE Workcell pneumatics](https://api.vex.com/v5/home/cpp/CTE_Workcell/Pneumatics.html)
- [vexide V5 SDK internals](https://internals.vexide.dev/sdk/)
