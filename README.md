# DOONOS

Documentation source is in [`docs/`](docs/). The VitePress site includes
getting-started, architecture, platform comparison, deployment research, and
hardware validation material. A GitHub Pages workflow is in
[`.github/workflows/docs.yml`](.github/workflows/docs.yml).

DOONOS is an independent C++ platform for VEX V5 programs. It targets VEXos as
the host firmware and is not intended to replace VEXos.

## Status

This project is an early prototype. It contains control math, a cooperative
scheduler, and device-facing APIs backed by injectable I/O callbacks. There is
no VEXos jump-table adapter, startup code, linker script, loadable program
image, or verified deployment implementation. No program has been loaded or
run on a V5 Brain.

## Research leads

- The vexide startup notes describe VEXos loading a program at `0x03800000`,
  reading a 32-byte code signature, and entering at `0x03800020`. The notes
  describe the signature prefix as `XVX5`. Treat these as hypotheses to
  corroborate and test before using them in DOONOS.
- The vexide SDK notes describe firmware services exposed through a jump table
  at `0x037FC000`; individual offsets and signatures must be tied to a
  documented firmware/API version before use.
- VEX documents the VEXcode C++ API separately from its deployment process.
  That reference does not by itself establish a standalone C++ toolchain,
  binary layout, or stable firmware ABI.
- vexide's `cargo-v5` documents a working build/upload workflow for its Rust
  runtime. It is a useful deployment research lead, not a DOONOS dependency or
  proof that a native C++ image is compatible.

The API inventory and its support criteria are in
[`docs/API-COVERAGE.md`](docs/API-COVERAGE.md). The current interfaces are not
evidence of VEXos ABI support or hardware compatibility.

The current loader/ABI evidence and deployment research are recorded in
[`docs/EXECUTION-MODEL.md`](docs/EXECUTION-MODEL.md) and
[`docs/DEPLOYMENT.md`](docs/DEPLOYMENT.md). They document research findings,
not a DOONOS-compatible build or upload path.
The safe test and recovery checklist is in
[`docs/HARDWARE-VALIDATION.md`](docs/HARDWARE-VALIDATION.md).

## Development gates

1. Corroborate loader entry, image format, memory layout, startup contract, and
   firmware ABI/versioning from independent references.
2. Choose and document a C++ cross-toolchain, runtime, linker layout, and
   deployment flow; prove the minimal image on a physical Brain before adding
   runtime or device APIs.
3. Add only firmware APIs and device behaviors with verified signatures and
   hardware tests. Document unsupported cases and VEXos version assumptions.
4. Build reusable CLI build/deploy tools, then make the VS Code extension
   invoke those tools rather than duplicating their logic.

## References

- [vexide startup internals](https://internals.vexide.dev/technical/startup)
- [vexide V5 SDK internals](https://internals.vexide.dev/sdk/)
- [VEX V5 C++ API reference](https://api.vex.com/v5/home/cpp/index.html)
- [VEX: Downloading and running a VEXcode Pro V5 project](https://kb.vex.com/hc/en-us/articles/360036283471-Downloading-and-Running-a-Project-in-VEXcode-Pro-V5)
- [vexide building and uploading](https://vexide.dev/docs/building-uploading/)
- [vexide/cargo-v5](https://github.com/vexide/cargo-v5)
- [vexide/vex-sdk](https://github.com/vexide/vex-sdk)
