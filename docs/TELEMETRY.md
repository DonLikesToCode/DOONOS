# Telemetry and replay

## status

Callback-based telemetry recording and replay is implemented in
`src/telemetry.cpp` and declared in `include/doonos/telemetry.hpp` through
`SerialIO`, `StorageIO`, `IO`, `Sample`, and `Protocol`. `doonos.h` now includes
the telemetry and simulation headers. No dedicated telemetry or simulation
tests are present, and no concrete VEXos SD-card or serial backend is provided.

The callback boundary is application-owned: serial read/write callbacks and
storage present/append callbacks receive an explicit `context`. The existing
`MotorIO`, `ThreeWireIO`, `SensorIO`, `ControllerIO`, `RadioLinkIO`, and
`RuntimeHooks` declarations are separate. None of these callback tables is a
VEXos adapter.

## official SD-card reference

The VEX V5 C++ API documents [`Brain.SDcard`](https://api.vex.com/v5/home/cpp/Brain/SDcard.html)
file operations for existence, size, loading, saving, and appending. The
reference also states:

- the card must be inserted before file operations;
- the card must use FAT32;
- cards larger than 32 GB are typically exFAT and are not compatible;
- files must be in the root directory;
- file names and paths are case-sensitive.

The VEXcode API documents `appendfile` as appending to an existing file.
Accordingly, a storage adapter must create or initialize the telemetry log
first—for example, by using the documented `savefile` behavior—before relying
on repeated `appendfile` calls. This is VEXcode API evidence for application
behavior; it does not demonstrate or verify any standalone VEXos jump-table
signature or offset.

This is useful operational guidance for a future storage backend. It does not
implement a DOONOS adapter and does not verify standalone VEXos jump-table
signatures or offsets. There is currently no concrete implementation of
`StorageIO`, no SD-card callback implementation, and no Brain test. A
`D1,S` or `D1,G` file may be used only by application code supplied by the
caller until that implementation and the exact standalone ABI are verified.

## line format

D1 uses two newline-delimited line types:

```text
D1,S,<motorId>,<sequence>,<timeMs>,<positionMilliDeg>,<targetMilliDeg>,<outputMilliV>,<kpMicro>,<kiMicro>,<kdMicro>,<kfMicro>,<ksMicro>,<kvMicro>,<kaMicro>,<kgMicro>
D1,G,<motorId>,<kpMicro>,<kiMicro>,<kdMicro>,<kfMicro>,<ksMicro>,<kvMicro>,<kaMicro>,<kgMicro>
```

Rules:

- `D1,S` records one `telemetry::Sample`. `motorId` is signed, `sequence` and
  `timeMs` are unsigned, and positions/target/output are millidegrees or
  millivolts as named. Gain fields are micro-unit integers corresponding to
  `Gains.kP` through `Gains.kG`.
- `D1,G` applies gains to a signed motor ID. All eight gain fields are required
  integer micro-unit values.
- No D1 record may omit fields or add a path-plan or trajectory field.
- Lines are ASCII and newline terminated. Unknown record types are diagnostics,
  not instructions to execute.
- A recorder or replay tool must preserve a record's source revision and units.
  The field names make the units explicit for D1 records.

These formats document the intended protocol for the declaration. They are not
a claim that `Protocol` is implemented or serializes/transmits data.

## recording

Recording is represented by `Protocol::capture`,
`Protocol::setRecording`, and `StorageIO::append`. An application must supply
an attached `ServoMotor` and callback-backed serial/storage I/O.
`capture(motorId, timeMs)` reads the attached servo's measured position, target,
commanded voltage, and controller gains and stores or emits a D1,S sample.
`Protocol` derives from `PeriodicTask`; it can be registered explicitly with
`registerWithScheduler()` and removed with `unregisterFromScheduler()`.
Its `periodicUpdate` polls serial input and captures attached motors at the
supplied elapsed-time interval.

The callback must be application-owned and optional. A recording failure must
not change the PID calculation or motor command; an application must stop or
zero actuation before continuing if it is using telemetry to troubleshoot
unsafe hardware behavior.

## replay

Replay is represented by `Protocol::beginReplay`, `replayNext`,
and `endReplay`. RAM replay uses the implementation's ring of 128 `Sample`
records and emits the retained D1,S records through `SerialIO::write`.
Storage replay is selected with `beginStorageReplay()` and reads newline- or
record-delimited lines through `StorageIO::readRecord`; a zero-length read is
the storage EOF indication.

`poll()` reads lines from `SerialIO::read` and processes D1,G gain records.
`processLine()` validates a complete D1,G line and applies the eight micro-unit
gain fields to the attached servo with `setControllerGains`.
This supports gain updates from serial input only when an application supplies
working `SerialIO` callbacks.

Replay does not prove device behavior, callback correctness, VEXos timing, or
hardware safety. It does not replay motor writes or sensor reads unless a
separate test callback implementation is explicitly provided.
