# V5 execution model research

This records public-reference evidence to guide validation. It is not a
hardware-verified specification, a VEX guarantee, or an implementation recipe.
No DOONOS image has been built or run on a Brain.

## Program image and entry

| Finding | Evidence | Status |
| --- | --- | --- |
| VEXos user images are placed at `0x03800000`; the normal program entry is `+0x20` (`0x03800020`). | [vexide startup notes](https://internals.vexide.dev/technical/startup); [vexide linker script](https://github.com/vexide/vexide/blob/main/packages/vexide-startup/link/vexide.ld); [PROS V5 linker script](https://github.com/purduesigbots/pros/blob/develop-pros-4/firmware/v5-common.ld) | Corroborated by community linker/startup sources; not tested by DOONOS on hardware. |
| A 32-byte boot/signature area precedes the entry code; vexide describes the `XVX5` magic. | [vexide startup notes](https://internals.vexide.dev/technical/startup); [vexide `CodeSignature`](https://github.com/vexide/vexide/blob/main/packages/vexide-core/src/program.rs); [PROS linker script](https://github.com/purduesigbots/pros/blob/develop-pros-4/firmware/v5-common.ld) | Layout corroborated in community sources. Signature fields/options and reserved bits still require version-specific validation. |
| A raw flat `.bin` is distinct from the intermediate ELF. cargo-v5 converts ELF loadable sections into a flat image. | [cargo-v5 build source](https://github.com/vexide/cargo-v5/blob/main/src/commands/build.rs) | Observed in a Rust build tool only; does not define a C++ DOONOS image format. |

The address and header claims are explicitly treated as hypotheses until
validated with a minimal test image and a recorded Brain/VEXos version. ELF
successfully linking is not proof that VEXos accepts its output.

## Memory and startup

Public/community linker scripts use different layouts and startup strategies.
For example, the cited PROS linker configuration places cold memory at
`0x03800000`, defines hot memory at `0x07800000`, and reserves a heap beginning
at `0x04A00000`; vexide has its own linker additions for the code signature,
entry, and optional patch/linked-file regions. These are project-specific
linker configurations, not a complete or guaranteed V5 physical memory map.
DOONOS must reconcile the layouts for its chosen C++ toolchain before adopting
any boundary or size.

A C++ runtime additionally needs a proven contract for initial stack state,
`.data`/`.bss`, global constructor execution (`.init_array` or equivalent),
heap initialization, termination/yield behavior, and any exception/unwind
support. Existing runtimes handle these differently; none has yet been adopted.
The V5 Brain's shared processor/runtime behavior and VEXos service-yield
requirements must also be established before a scheduler is added.

As examples of why CRT behavior needs an explicit choice: vexide startup says
it does not call libc-style global constructors unless the program explicitly
calls `__libc_init_array`; the PROS linker script retains `.ctors` and
`.init_array` sections as part of its runtime layout. Neither fact establishes
the correct initialization sequence for an independent DOONOS image.

## Firmware service ABI

VEXos SDK calls are described by vexide as ordinary function calls through a
fixed jump-table base at `0x037FC000`; the target function addresses are read
from table entries. This is not a direct call to a fixed implementation
address. The base and specific entry mappings appear in several community
references, but firmware offset stability is not guaranteed.

The [vex-sdk-jumptable README](https://github.com/vexide/vex-sdk/tree/main/packages/vex-sdk-jumptable)
explicitly disclaims stability guarantees. The [VEXAPI research repository](https://github.com/cetio/VEXAPI)
says its firmware snapshot is VEXos 1.1.2.0 from January 2024, lacks hardware
validation, and may be incomplete or version-specific. Therefore DOONOS must
not use an offset or inferred signature without recording its exact source,
firmware/API version, corroboration, and Brain test result.

One published example disassembles `vexDeviceMotorVoltageSet` to use jump-table
offset `0x35C`. This is useful as a cross-reference for the cited SDK snapshot,
not a value to bake into DOONOS without version evidence and a hardware test.

## Toolchain decision: pending

No C++ compiler target, ABI flags, linker script, CRT/startup, VEX SDK library,
or binary conversion has been selected. Existing references provide candidates,
not a verified DOONOS toolchain:

- PROS has a GCC C/C++ toolchain and its own linker/startup/runtime, but its
  kernel depends on VEX's proprietary SDK. Its whole project setup is not a
  freestanding DOONOS build recipe.
- vexide documents a Rust V5 target and a separate open-source jump-table
  implementation. Those do not establish equivalent C++ compiler flags or
  runtime support.
- The public VEX C++ API reference documents VEXcode-level classes; it does
  not specify a standalone compiler, loader contract, or versioned jump-table
  ABI.
- Ion's indexed GitHub result describes use of the PROS ARM compiler and
  `vexcom`, but its repository returned 404 when inspected. Its claimed memory
  layout or implementation details could not be independently checked and
  are not used as evidence here.

A local code-generation probe using Clang accepted
`-target armv7a-none-eabihf -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard
-ffreestanding -nostdlib -fno-exceptions -fno-rtti` and emitted an ELF32 ARM
EABI5 relocatable object. This verifies only that the installed Clang can emit
an ARM object with those options. It does not verify the VEX calling
convention, final link, startup/runtime requirements, flat binary layout, or
VEXos compatibility. These flags remain a candidate, not a chosen toolchain.

Before implementing startup, build a minimal image with the eventual C++
toolchain, inspect its sections and load addresses, deploy it to a Brain, and
verify the entry and a harmless observable output. Record the Brain hardware
revision, VEXos version, compiler version, and exact build/deploy artifacts.

## Sources

- [VEX V5 Brain specifications](https://kb.vex.com/hc/en-us/articles/360060662352-Understanding-the-V5-Robot-Brain)
- [vexide startup internals](https://internals.vexide.dev/technical/startup)
- [vexide SDK internals](https://internals.vexide.dev/sdk/)
- [vexide startup linker script](https://github.com/vexide/vexide/blob/main/packages/vexide-startup/link/vexide.ld)
- [vexide startup implementation and C runtime note](https://github.com/vexide/vexide/blob/main/packages/vexide-startup/src/lib.rs)
- [PROS V5 linker script](https://github.com/purduesigbots/pros/blob/develop-pros-4/firmware/v5.ld)
- [PROS V5 common linker script](https://github.com/purduesigbots/pros/blob/develop-pros-4/firmware/v5-common.ld)
- [vex-sdk-jumptable](https://github.com/vexide/vex-sdk/tree/main/packages/vex-sdk-jumptable)
- [VEXAPI research and limitations](https://github.com/cetio/VEXAPI)
- [cargo-v5 build source](https://github.com/vexide/cargo-v5/blob/main/src/commands/build.rs)
