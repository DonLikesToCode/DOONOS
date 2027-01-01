# implementation boundaries

## implemented frontend APIs

The following APIs are implemented in the source and covered by host tests:

- motor configuration, voltage, brake, limits, slewing, groups, output followers,
  servo targets, soft limits, setpoint followers
- PID, feedforward, slew limiting, debouncing
- 3-wire digital input/output, analog input, limit switch, quadrature encoder,
  solenoid toggle, trigger combinations and callbacks
- inertial, rotation, optical, distance, GPS, and vision sensor wrappers
- controller axes, buttons, rumble, and connection state
- radio link connection state
- cooperative scheduler and runtime hooks

The host tests use injectable callback tables. They validate calculations,
callback routing, and frontend state, but do not exercise VEX hardware.

Telemetry and replay are implemented in `src/telemetry.cpp` and declared by
`include/doonos/telemetry.hpp`; `doonos.h` includes both telemetry and
simulation headers. RAM replay is capped at 128 samples, and storage replay
reads records through `StorageIO::readRecord`.

`simulation::Simulation` provides injected motor, sensor, and 3-wire callback
tables with read-only diagnostics. These implementations do not create a
VEXos SD-card or serial adapter or verify any standalone ABI. No dedicated
telemetry/simulation tests are present.

## requested APIs not implemented

The following capabilities are not implemented:

- CTE Workcell Pneumatic Solenoid API
- Brain touchscreen access
- Brain timing and battery APIs
- Brain SD-card APIs
- a concrete VEXos motor, sensor, controller, or radio ABI adapter
- a concrete VEXos 3-wire adapter
- startup code and loader integration
- a validated linker script or loadable program image
- a USB or Brain upload implementation

`Piston` is only `using Piston = Solenoid`; it is not implementation of a
requested pneumatic API.

## callback and backend limitations

Every hardware-facing subsystem uses an injected callback table and a process
global backend pointer. Callbacks receive an explicit `context`.

There is no callback for Brain stop, device disconnect cleanup, or safe power
shutdown beyond the application calling stop or setting zero voltage. The
frontend has no independent hardware watchdog.

The runtime hook `yieldToVexos` is not an implementation of VEXos yielding.
The callback must supply real firmware behavior.

Motor, sensor, controller, 3-wire, and radio callbacks are not evidence that
function signatures or behavior match VEXos. `vexos.hpp` exposes a jump-table
base constant as research data:

```cpp
namespace doonos {
namespace vexos {

static const uintptr_t kJumpTableBase = 0x037FC000UL;

}
}
```

No jump-table offset or calling signature has been implemented or validated.

## hardware validation limitations

No DOONOS image has been tested on a V5 Brain. The ARM objects, scheduler,
callback tables, and Makefile upload gate are build and test scaffolding, not
proof of VEXos compatibility.

The Makefile refuses `upload` unless `DOONOS_ABI_VALIDATED=1`, `BIN` exists,
and `SLOT` is 1 through 8. That is a safety gate, not hardware validation.

Before hardware use, the ABI, startup contract, image format, and upload path
must be established and tested on the exact Brain and VEXos firmware revision.
Motor, servo, solenoid, and pneumatic behavior should remain disabled or
mechanically secured until callback and stop behavior are proven.
