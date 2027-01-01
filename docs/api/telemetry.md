# Telemetry, simulation, and tuning

## Telemetry::Protocol

`doonos::telemetry::Protocol` captures servo controller state, sends samples,
accepts gain updates, and replays stored samples.

```cpp
struct Sample {
  int16_t motorId;
  uint32_t sequence;
  uint32_t timeMs;
  int32_t positionMilliDeg;
  int32_t targetMilliDeg;
  int32_t outputMilliV;
  int32_t kpMicro, kiMicro, kdMicro, kfMicro;
  int32_t ksMicro, kvMicro, kaMicro, kgMicro;
};
```

`motorId` identifies the attached servo. Each capture increments its sequence
number. Positions and targets use millidegrees, output uses millivolts, and
gain fields use micro-units.

```cpp
struct SerialIO {
  void* context;
  Status (*read)(void*, char* buffer, uint16_t capacity, uint16_t* bytesRead);
  Status (*write)(void*, const char* buffer, uint16_t length);
};

struct StorageIO {
  void* context;
  bool (*present)(void*);
  Status (*append)(void*, const char* buffer, uint16_t length);
  Status (*readRecord)(void*, char* buffer, uint16_t capacity,
                       uint16_t* length);
};

struct IO {
  SerialIO serial;
  StorageIO storage;
};

class Protocol : public PeriodicTask {
 public:
  static const uint8_t kMaxMotors = 21;
  static const uint8_t kRecordCapacity = 128;
  static const uint16_t kMaxLineBytes = 192;
  static const uint16_t kReadCapacity = 64;

  Protocol();
  ~Protocol() override;

  Status configure(const IO& io);
  Status attachMotor(int16_t motorId, hardware::ServoMotor& motor);
  void detachMotor(int16_t motorId);
  Status registerWithScheduler();
  void unregisterFromScheduler();

  Status capture(int16_t motorId, uint32_t timeMs);
  Status processLine(const char* line, uint16_t length);
  Status poll();
  Status periodicUpdate(float dt) override;

  Status setRecording(bool enabled);
  bool recording() const;
  Status beginReplay();
  Status beginStorageReplay();
  Status replayNext(bool* emitted);
  void endReplay();
  uint8_t recordedCount() const;
};
```

`configure` installs serial and storage callbacks. Attach up to 21 servos by
ID, then register the protocol explicitly with the scheduler. Reusing an ID
updates its servo; attaching one servo under a second ID returns
`Status::invalid_argument`. `detachMotor` removes the matching ID.
`periodicUpdate` advances its millisecond clock, polls serial input when
available, and captures attached servos when a sink is configured.

```cpp compile
Status sendSerial(void*, const char*, uint16_t);
bool storagePresent(void*);
Status appendStorage(void*, const char*, uint16_t);
Status readStorageRecord(void*, char*, uint16_t, uint16_t*);

hardware::ServoMotor arm(7, hardware::Gearset::red,
                         hardware::MotorType::standard_5_5w,
                         Gains{18.0f, 0.0f, 0.4f, 0.0f,
                               0.0f, 0.0f, 0.0f, 900.0f});
telemetry::IO io = {};
io.serial.write = sendSerial;
io.storage.present = storagePresent;
io.storage.append = appendStorage;
io.storage.readRecord = readStorageRecord;

telemetry::Protocol log;
log.configure(io);
log.attachMotor(1, arm);
log.registerWithScheduler();
```

`setRecording(true)` requires configured storage `present` and `append`
callbacks and a present storage device. `capture` records locally while
recording is enabled and writes to the available serial sink. The in-memory
ring retains at most 128 samples.

`unregisterFromScheduler` removes the protocol from periodic updates.
`recording()` reports the active storage-recording state.

## Sample and gain records

Samples use the newline-terminated `D1,S` format:

```text
D1,S,<motorId>,<sequence>,<timeMs>,<positionMilliDeg>,<targetMilliDeg>,<outputMilliV>,<kpMicro>,<kiMicro>,<kdMicro>,<kfMicro>,<ksMicro>,<kvMicro>,<kaMicro>,<kgMicro>
```

Position and target are scaled by 1,000; output is millivolts; gain fields are
scaled by 1,000,000.

Gain updates use `D1,G` with the motor ID and all eight gains:

```text
D1,G,<motorId>,<kpMicro>,<kiMicro>,<kdMicro>,<kfMicro>,<ksMicro>,<kvMicro>,<kaMicro>,<kgMicro>
```

`poll` reads newline-delimited input and applies valid D1,G records to the
attached servo. `processLine` validates and processes one complete record.
Unknown record types return `Status::unsupported`.

## Replay

- `beginReplay` starts replay of the in-memory ring.
- `beginStorageReplay` reads records through `StorageIO::readRecord` and emits
  each sample through `SerialIO::write`. It requires a present callback, a
  record reader, and a serial writer.
- `replayNext` writes the next record and reports whether a sample was emitted.
- `endReplay` stops replay and clears replay state.
- `recordedCount` returns the number of retained in-memory samples.

## Simulation

`doonos::simulation::Simulation` provides in-process implementations of
`MotorIO`, `SensorIO`, and `ThreeWireIO`. Install its public callback tables
with the corresponding hardware `install...IO` functions:

```cpp
class Simulation {
 public:
  static const uint8_t kMaxMotorPorts = 21;
  static const uint8_t kMaxSmartPorts = 21;
  static const uint8_t kMaxThreeWirePorts = 8;
  static const uint8_t kPropertySlots = 16;
  static const uint8_t kVisionSlots = 8;

  Simulation();

  MotorIO motorIO;
  SensorIO sensorIO;
  ThreeWireIO threeWireIO;

  Status step(float dt);
  Status setMotorPosition(int8_t signedPort, float degrees);
  Status motorPosition(int8_t signedPort, float* degrees) const;
  Status motorVoltage(int8_t signedPort, float* millivolts) const;
  Status setSensorValue(int8_t port, SensorKind kind,
                        SensorProperty property, uint8_t objectIndex,
                        float value);
  Status sensorValue(int8_t port, SensorKind kind,
                     SensorProperty property, uint8_t objectIndex,
                     float* value) const;
  Status setDigital(char port, bool value);
  Status setAnalog(char port, int32_t value);
  Status setEncoder(char portA, char portB, int32_t counts);
  Status digital(char port, bool* value) const;
  Status analog(char port, int32_t* value) const;
  Status encoder(char portA, char portB, int32_t* counts) const;
  void reset();
};
```

Ports and values are validated by each operation. `step(dt)` requires positive
elapsed time and advances the motor-position model.

```cpp compile
simulation::Simulation sim;
hardware::installMotorIO(&sim.motorIO);
hardware::installSensorIO(&sim.sensorIO);
hardware::installThreeWireIO(&sim.threeWireIO);

hardware::Motor motor(1, hardware::Gearset::green,
                      hardware::MotorType::standard_11w);
motor.setVoltage(6000.0f);
doonos::scheduler().runOnce(0.010f);
sim.step(0.010f);
```

The simulation API can set and read motor position and voltage, smart sensor
properties, digital and analog inputs, and encoder counts. `step(dt)` advances
its simple motor-position model.

## Diagnostics

```cpp
enum class DiagnosticSeverity : uint8_t {
  healthy, missing, failing, unsupported
};

enum class DiagnosticKind : uint8_t {
  motor_read_position, motor_write_voltage, motor_configure,
  sensor_read, sensor_calibrate, three_wire_read_digital,
  three_wire_write_digital, three_wire_read_analog,
  three_wire_read_encoder
};

struct DiagnosticEntry {
  DiagnosticKind kind;
  DiagnosticSeverity severity;
  Status status;
  int8_t signedPort;
  char threeWirePort;
};

struct DiagnosticReport {
  static const uint8_t kCapacity = 16;
  DiagnosticEntry entries[kCapacity];
  uint8_t count;

  bool ok() const;
  bool safeForHardwareReadOnly() const;
};
```

`ok()` returns false when an entry is missing or failing.
`safeForHardwareReadOnly()` checks diagnostic results for read operations.
The diagnostic functions accept callback tables and a report pointer:

```cpp
Status diagnoseMotorIO(const MotorIO* io, int8_t signedPort,
                       DiagnosticReport* report);
Status diagnoseSensorIO(const SensorIO* io, int8_t port,
                        DiagnosticReport* report);
Status diagnoseSensorIO(const SensorIO* io, int8_t port, SensorKind kind,
                        SensorProperty property, DiagnosticReport* report);
Status diagnoseThreeWireIO(const ThreeWireIO* io,
                           DiagnosticReport* report);
Status diagnoseIO(const MotorIO* motor, const SensorIO* sensor,
                  const ThreeWireIO* threeWire, DiagnosticReport* report);
```

Each report entry includes the operation kind, severity, status, and relevant
motor or 3-wire port.
