---
layout: home

hero:
  name: DOONOS
  text: Independent C++ platform for VEX V5
  tagline: Research-first APIs, control math, and scheduler code with explicit hardware boundaries.
  actions:
    - theme: brand
      text: getting started
      link: /getting-started
    - theme: alt
      text: architecture
      link: /architecture

features:
  - title: host-testable core
    details: PID, slewing, debouncing, motor groups, 3-wire devices, sensors, and a cooperative scheduler run as host C++.
  - title: injected I/O
    details: Device-facing APIs call supplied function tables. These callbacks are implementation interfaces, not VEXos bindings.
  - title: conservative hardware status
    details: No startup code, linker script, flat image, Brain test, verified jump-table ABI, or upload implementation.
  - title: planned host workflows
    details: Callback-based telemetry/replay, PID tuning, simulation, and diagnostics are documented without claiming VEXos or hardware support.
---

# project status

DOONOS is an early prototype. It has host-side control and device abstractions, but it is not a complete or hardware-verified V5 runtime.

The Makefile currently supports host tests and ARM relocatable object compilation. It does not link an executable, create a `.bin`, or invoke VEXos.

<div class="tip custom-block">

**not yet verified**

The `0x037FC000` jump-table constant is research context only. No DOONOS I/O implementation has verified offsets or signatures on a Brain.

</div>
