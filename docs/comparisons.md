# platform comparison

This page compares development and integration models. It does not claim feature parity and does not add FRC-specific features to DOONOS.

| platform | relationship to firmware and tooling | DOONOS comparison |
| --- | --- | --- |
| VEXcode C++ | C++ API and downloadable VEX IDE workflow for V5. | VEXcode APIs establish some public device concepts, but they do not prove a standalone DOONOS loader or firmware ABI. |
| PROS | V5 C/C++ ecosystem with a kernel, toolchain, linker/startup support, CLI, and SDK integration. | DOONOS currently has frontend and control code only. It has no equivalent kernel, startup, linker script, CLI, or validated hardware transport. |
| vexide | Rust V5 runtime with startup and jump-table research/implementation. | Provides deployment and ABI research leads. The Rust implementation does not establish a C++ image or DOONOS compatibility. |
| Ion | Community V5 SDK/IDE work referenced during research. | Public source evidence was insufficient for a concrete implementation claim. Ion is not used as a current dependency or deployment proof. |
| WPILib | FRC-focused Java/C++ framework, including FRC hardware abstractions and competition control patterns. | Useful for general concepts such as schedulers and control abstractions, but WPILib does not define V5/VEXos support or hardware behavior. This comparison does not introduce FRC features or targets. |

## VEXcode

VEXcode offers a complete V5-oriented authoring and deployment experience. DOONOS's public C++ classes are independent frontend abstractions. The Makefile is not a replacement for VEXcode, and no API wrapper is described as VEXos-compatible until its callback implementation is verified.

## PROS

PROS includes integrated runtime and deployment pieces that DOONOS does not yet have. Its linker, startup, SDK, CLI, and device behavior are a useful ecosystem reference, not automatically reusable without establishing licenses, compatibility, and VEXos ABI boundaries.

## vexide

vexide demonstrates that community research can lead to a Rust executable and upload workflow. It also documents loader and startup hypotheses. DOONOS has copied no implementation recipe into a final C++ runtime.

## Ion

An indexed Ion reference was incomplete and the repository could not be inspected. It therefore is not evidence for DOONOS implementation decisions.

## WPILib

WPILib is organized around FRC mechanics and competition APIs. A generic scheduler or PID pattern can inform design, but DOONOS intentionally remains scoped to V5 work. It does not add FRC game features, FRC hardware, roboRIO support, or WPILib APIs.
