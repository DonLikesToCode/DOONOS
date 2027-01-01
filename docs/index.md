---
layout: home

hero:
  name: DOONOS
  text: C++ tools for VEX V5 robots
  tagline: Build robot behavior with typed device APIs, control math, and scheduled updates.
  actions:
    - theme: brand
      text: Get started
      link: /getting-started
    - theme: alt
      text: Browse the API
      link: /api/

features:
  - title: Control systems
    details: Compose PID, feedforward, slew limiting, and debouncing for responsive robot behavior.
  - title: Hardware APIs
    details: Work with motors, sensors, controller inputs, ADI ports, and triggers through clear C++ interfaces.
  - title: Testable robot code
    details: Use callback-based I/O, a periodic scheduler, simulation, telemetry, and replay in focused workflows.
---

# Build robot behavior with DOONOS

DOONOS is a modular C++ library for robot control and hardware-facing APIs.
Its umbrella header, `doonos.h`, brings control math, device wrappers, runtime
tools, simulation, and telemetry into one project.

## Start here

- [Getting started](getting-started.md) — build the host tests and ARM objects,
  then compose a control loop.
- [API reference](api/index.md) — browse every public module and class.
- [Architecture](architecture.md) — see how applications, callbacks, and the
  scheduler fit together.

## A familiar workflow

```cpp compile
const doonos::control::Gains gains =
    {2.0f, 0.0f, 0.1f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
doonos::control::PIDController controller(gains);
controller.setOutputRange(-12.0f, 12.0f);

float output = 0.0f;
controller.calculate(90.0f, 20.0f, 0.010f, 0.0f, 0.0f, 0.0f, &output);
```

The Makefile runs native tests with `make test` and compiles ARM relocatable
objects with `make build`.
