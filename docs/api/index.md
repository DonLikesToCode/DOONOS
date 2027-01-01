# API reference

Include `doonos.h` to access the public API:

```cpp
#include "doonos.h"
```

| Module | What it provides |
| --- | --- |
| [PID and control](pid.md) | PID, feedforward, slew limiting, and debouncing |
| [Motors](motors.md) | Motors, motor groups, and closed-loop servos |
| [3-wire and triggers](three-wire.md) | ADI I/O, solenoids, switches, encoders, and button events |
| [Sensors and peripherals](sensors.md) | Smart sensors, controllers, and radio link |
| [Telemetry and simulation](telemetry.md) | Samples, replay, gain updates, simulated I/O, and diagnostics |
| [Runtime and scheduler](runtime.md) | Periodic tasks, scheduler, and runtime hooks |
| [Status values](status.md) | Results returned by public operations |

## Device setup

Hardware APIs use callback tables. Install the relevant table during
application setup, then construct and use the typed wrapper:

```cpp compile
doonos::hardware::MotorIO io = {
    &device, configureMotor, writeMotorVoltage, readMotorPosition};
doonos::hardware::installMotorIO(&io);

doonos::hardware::Motor motor(
    1, doonos::hardware::Gearset::green,
    doonos::hardware::MotorType::standard_11w);
motor.setVoltage(5000.0f);
```

Each subsystem has its own callback type. The callbacks receive an application
context pointer and return `doonos::Status`.
