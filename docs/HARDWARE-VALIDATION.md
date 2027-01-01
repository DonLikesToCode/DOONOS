# Hardware validation and recovery

No DOONOS image has been tested on a Brain. Use this checklist only after the
image format and deployment path have been established. Keep one known-good
program slot untouched during experiments.

There is no concrete VEXos SD-card or serial adapter in this repository. There
is no linked `.bin`, `link.ld`, or `startup.S`, and no Brain test. A serial
terminal or candidate port finder must not be described as successful SD or
upload integration.

## Before a test

1. Record the Brain identifier/revision, VEXos version, compiler version,
   source revision, build artifact hash, selected slot, and upload log.
2. Put the robot on a stable stand or otherwise secure it. Remove or disable
   mechanisms that could move unexpectedly. Start with a harmless Brain-screen
   output test; do not begin with motor or pneumatic actuation.
3. Confirm the system/communications USB port is selected, the intended
   **unused** slot is shown, and the transfer will not replace the known-good
   program.
4. Use the Brain's screen to start the image. Run tethered only when the robot
   is stationary; VEX's VS Code instructions warn that tethered run is for a
   stationary robot.

## If a test image does not start or behaves unexpectedly

1. If it is running and the Brain is connected, use the documented VEXcode
   Stop control if available. If it may actuate hardware, prioritize stopping
   and securing the robot over collecting logs.
2. Return to the Brain's program menu and select the untouched known-good
   slot. Do not repeatedly overwrite slots or try undocumented reset commands.
3. If the Brain still responds but will not connect, check the USB/system port
   and VEXos firmware status using VEXcode or the VEX Firmware Utility.
4. Update VEXos only if the official tool reports an update is required. Keep
   the Brain connected and powered during the update; after the tool confirms
   completion, power-cycle as directed. An OS firmware update is not a
   documented repair for a malformed user program image.
5. If the Brain remains unresponsive or its status is unclear, stop testing.
   Capture the Firmware Utility's system information and contact VEX Support.
   Do not attempt to erase firmware, write memory directly, or use an
   undocumented boot/recovery mode.
6. Preserve the failed image and logs separately from the known-good slot;
   record exactly which stage failed (build, connect, transfer, start, or
   runtime) before changing the toolchain or ABI assumptions.

The official references reviewed document firmware updates and normal program
slot operation, but do not describe a general recovery procedure for a
malformed custom program image. The steps above intentionally avoid claiming
that firmware update or power cycling repairs a bad program. Validate this
procedure with a Brain before relying on it.

## Sources

- [VEX V5 Brain slots and device specifications](https://kb.vex.com/hc/en-us/articles/360060662352-Understanding-the-V5-Robot-Brain)
- [VEX VS Code download, run, and stop](https://kb.vex.com/hc/en-us/articles/21412349719956-Downloading-and-Running-a-VEX-Project-in-VS-Code)
- [VEX USB Brain connection and port selection](https://kb.vex.com/hc/en-us/articles/56222552019092-Connecting-Your-VEX-V5-Brain-to-VEXcode-5-USB)
- [VEX V5 firmware update in VEXcode](https://kb.vex.com/hc/en-us/articles/360047646811-Get-Started-with-VEXcode-V5-Firmware)
- [VEX V5 Firmware Utility and system information](https://kb.vex.com/hc/en-us/articles/6351088968596-Understanding-the-VEX-V5-Firmware-Utility)
