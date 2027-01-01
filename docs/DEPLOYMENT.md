# Deployment and VS Code research

This is a research summary, not a working DOONOS uploader. Device discovery,
transfer, slot mapping, and recovery still require implementation and tests
with real V5 hardware.

The conservative physical test and recovery checklist is in
[`HARDWARE-VALIDATION.md`](HARDWARE-VALIDATION.md).

## Brain connection and transfer

VEX documents a wired Brain connection over USB. A direct Brain connection
exposes a system/communications port for Brain commands and a user port for
program console output. Port selection differs by OS: VEX currently documents
the Communications port on Windows and the lower-numbered Brain port on
macOS/Chromebook for the system connection; the other port is used for the
console. This is a selection hint, not a guaranteed enumeration order, so
DOONOS must identify ports using device metadata and show the choice clearly.

The [vexide serial deep dive](https://vexide.dev/blog/posts/serial-deep-dive/)
describes a reverse-engineered binary protocol used by VEXcode and community
tools, including CDC and CDC2 packets, acknowledgements, and CRC16 checks.
There is no public official packet-level specification in the references
reviewed. DOONOS has no protocol implementation; packet constants or upload
semantics must be corroborated against maintained code and exercised on a
Brain before use.

## Program slots

VEX documents eight user program slots, numbered 1 through 8; downloading
replaces the selected slot's prior program. Some low-level community APIs use
zero-based slot arguments even though the user-facing slot numbers are 1-based.
The DOONOS CLI/extension must present slots as 1–8 and test any conversion at
the transfer boundary. Never silently select a slot or overwrite a program.

## CLI-first design

The extension should invoke a reusable DOONOS CLI for build, device listing,
upload, run, and stop. It should not implement serial packets or rebuild/upload
logic itself. A machine-readable progress/status mode and persistent log files
will let the extension stream progress and show actionable failures while
keeping the same commands usable in a terminal.

The current extension is a frontend prototype: it creates project files, runs
`make build`, parses compiler diagnostics, prompts for slots 1–8, and invokes
the existing Makefile upload gate for a separately selected `.bin`. It also
offers a serial terminal and a live PID/feedforward tuning panel; candidate
ports and the D1 protocol are unverified. Upload still depends on the PROS CLI
and the explicit `DOONOS_ABI_VALIDATED=1` gate. The extension does not implement
program run or stop commands, and its upload helper does not verify deployment
success independently.

The implementation workflow must keep paths aligned with the published
repository root `DOONOS`:

- VitePress `base` must be `/DOONOS/`.
- the documentation GitHub Actions workflow must use `docs` as its
  `working-directory`;
- the Pages artifact must be `docs/.vitepress/dist`;
- repository-relative documentation links must remain valid under that path.

Potential implementation references include `cargo-v5` (Rust-specific) and
`pros-cli` (PROS project/runtime-oriented). They demonstrate working
device/transfer workflows but are not automatically suitable as DOONOS
dependencies. A backend can accept a flat binary as input, but whether that
image is valid for VEXos to load and run remains to be tested.

Source inspection found that PROS CLI has a direct-file upload path that can
take a standalone binary without a PROS project. It requires an explicit target
and slot in that mode, packages slot metadata, and does not validate the
binary's loader or runtime compatibility. Its metadata identifies the IDE as
PROS. This is a viable candidate for a thin upload adapter, not a proven DOONOS
uploader; it must be tested with a valid DOONOS image and Brain. `cargo-v5` can
also take `.bin` input, but its upload path is Cargo-project-oriented and marks
the program type as Rust.

The VS Code extension can then add project creation/opening, device and slot
Quick Picks, build/deploy/run/stop commands, an Output Channel for live logs,
and saved-log access. Package locally as a `.vsix` once Node.js and the
extension toolchain are available. Do not assume the VEX extension's internal
commands or `vexcom` interface are public or stable.

## Still to verify

- Discovery on macOS, Windows, and Linux, including multiple connected Brains
  and the distinction between system and user ports.
- Transfer framing, checksums, metadata, compression, completion/error
  responses, and interruption/recovery behavior.
- Slot indexing and overwrite behavior on hardware.
- Run/stop behavior, safe stop on disconnect, and available progress signals.
- Confirm the documented safe recovery checklist on hardware; distinguish a
  failed user program from an outdated or unresponsive VEXos installation.

## Sources

- [VEX USB connection instructions](https://kb.vex.com/hc/en-us/articles/56222552019092-Connecting-Your-VEX-V5-Brain-to-VEXcode-5-USB)
- [VEX VS Code download/run workflow](https://kb.vex.com/hc/en-us/articles/21412349719956-Downloading-and-Running-a-VEX-Project-in-VS-Code)
- [VEX V5 Brain specifications and eight slots](https://kb.vex.com/hc/en-us/articles/360060662352-Understanding-the-V5-Robot-Brain)
- [vexide serial protocol deep dive](https://vexide.dev/blog/posts/serial-deep-dive/)
- [PROS V5 port discovery and program upload](https://github.com/purduesigbots/pros-cli/blob/45aae5df262eab1246f4d74c5be7bd1a4916eb73/pros/serial/devices/vex/v5_device.py)
- [PROS CLI direct-file upload](https://github.com/purduesigbots/pros-cli/blob/45aae5df262eab1246f4d74c5be7bd1a4916eb73/pros/cli/upload.py)
- [cargo-v5 build/upload documentation](https://vexide.dev/docs/building-uploading/)
- [cargo-v5 upload source](https://github.com/vexide/cargo-v5/blob/main/src/commands/upload.rs)
- [VS Code extension anatomy](https://code.visualstudio.com/api/get-started/extension-anatomy)
- [VS Code extension packaging](https://code.visualstudio.com/api/working-with-extensions/publishing-extension)
