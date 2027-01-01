# DOONOS API reference

## include

include `doonos.h` to expose the public headers:

```cpp
#include "doonos.h"
```

The umbrella header includes the input, motor, PID, runtime, sensor,
simulation, status, telemetry, three-wire, and VEXos declarations.

## namespaces

- `doonos` contains status values, the periodic task, scheduler, runtime, and
  trigger APIs.
- `doonos::control` contains PID and signal utility classes.
- `doonos::hardware` contains motor, 3-wire, smart sensor, controller, and radio
  APIs.
- `doonos::simulation` contains host-backed callback tables and diagnostics.
- `doonos::telemetry` contains callback-based recording and replay APIs.
- `doonos::vexos` contains firmware constants.

## API pages

- [status](status.md)
- [runtime and scheduler](runtime.md)
- [PID and utilities](pid.md)
- [motors](motor.md)
- [3-wire devices and triggers](three-wire.md)
- [smart sensors and radio](sensors.md)
- [implementation boundaries](boundaries.md)

## support boundary

The classes in these pages are implemented frontends. They do not establish
hardware support. Device operations are delivered through injected C callback
tables. There is no concrete VEXos jump-table adapter, startup implementation,
loadable program image, or completed Brain deployment flow.

No DOONOS image has been loaded or run on a V5 Brain. Constructor and method
results should be verified against callback behavior and are not assumptions
about VEX hardware.
