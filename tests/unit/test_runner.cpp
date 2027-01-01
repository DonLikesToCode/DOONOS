#include "doonos.h"

#include <stdint.h>
#include <string.h>

#define CHECK(value)               \
  do {                             \
    if (!(value)) return __LINE__; \
  } while (false)

namespace {

using doonos::Status;
using namespace doonos::hardware;

struct HostState {
  float motorPositions[22];
  float motorVoltages[22];
  MotorConfiguration motorConfigurations[22];
  bool motorConfigured[22];
  uint16_t motorWrites;
  uint16_t motorReads;
  uint16_t motorConfigures;
  bool digitalInputs[8];
  bool digitalOutputs[8];
  int32_t analogInputs[8];
  int32_t encoderCounts;
  uint16_t digitalWrites;
  float sensorValues[16];
  uint16_t sensorReads;
  uint16_t sensorCalibrations;
  float controllerAxis;
  bool controllerButton;
  bool controllerConnected;
  bool radioConnected;
  uint16_t rumbleCalls;
  uint16_t buttonCalls;
  char serialInput[doonos::telemetry::Protocol::kReadCapacity];
  uint16_t serialInputLength;
  bool serialInputPending;
  char serialOutput[4096];
  uint16_t serialOutputLength;
  char storageRecords[doonos::telemetry::Protocol::kRecordCapacity]
                     [doonos::telemetry::Protocol::kMaxLineBytes];
  uint16_t storageLengths[doonos::telemetry::Protocol::kRecordCapacity];
  uint8_t storageCount;
  uint8_t storageReadIndex;
  bool storagePresent;
  uint16_t storageWrites;
  uint16_t storageReads;
  uint8_t triggerActions;
};

struct RuntimeTestState {
  uint32_t now;
  uint8_t runningChecks;
  uint8_t yields;
  uint8_t idleCalls;
  doonos::Status idleReason;
};

uint32_t runtimeNow(void* context) {
  return static_cast<RuntimeTestState*>(context)->now;
}

bool runtimeShouldRun(void* context) {
  RuntimeTestState* state = static_cast<RuntimeTestState*>(context);
  return state->runningChecks++ == 0;
}

Status runtimeYield(void* context, uint32_t periodMilliseconds) {
  RuntimeTestState* state = static_cast<RuntimeTestState*>(context);
  if (periodMilliseconds != 10) {
    return Status::invalid_argument;
  }
  ++state->yields;
  state->now += periodMilliseconds;
  return Status::ok;
}

Status runtimeSafeIdle(void* context, Status reason) {
  RuntimeTestState* state = static_cast<RuntimeTestState*>(context);
  ++state->idleCalls;
  state->idleReason = reason;
  return Status::ok;
}

class RuntimeCheckpointTask : public doonos::PeriodicTask {
 public:
  RuntimeCheckpointTask(RuntimeTestState* state, uint32_t elapsed,
                        bool checkpoint)
      : state_(state), elapsed_(elapsed), checkpoint_(checkpoint) {}

  Status periodicUpdate(float) {
    state_->now += elapsed_;
    return checkpoint_ ? doonos::runtimeCheckpoint() : Status::ok;
  }

 private:
  RuntimeTestState* state_;
  uint32_t elapsed_;
  bool checkpoint_;
};

uint8_t motorIndex(int8_t port) {
  return static_cast<uint8_t>(port < 0 ? -port : port);
}

uint8_t wireIndex(char port) {
  return static_cast<uint8_t>(port - 'A');
}

uint8_t propertyIndex(SensorProperty property) {
  return static_cast<uint8_t>(property);
}

Status configureMotor(void* context, int8_t port,
                      const MotorConfiguration* configuration) {
  HostState* state = static_cast<HostState*>(context);
  if (state == 0 || configuration == 0 || port == 0) {
    return Status::invalid_argument;
  }
  const uint8_t index = motorIndex(port);
  state->motorConfigurations[index] = *configuration;
  state->motorConfigured[index] = true;
  ++state->motorConfigures;
  return Status::ok;
}

Status writeMotor(void* context, int8_t port, float millivolts) {
  HostState* state = static_cast<HostState*>(context);
  if (state == 0 || port == 0) {
    return Status::invalid_argument;
  }
  state->motorVoltages[motorIndex(port)] = millivolts;
  ++state->motorWrites;
  return Status::ok;
}

Status readMotor(void* context, int8_t port, float* degrees) {
  HostState* state = static_cast<HostState*>(context);
  if (state == 0 || degrees == 0 || port == 0) {
    return Status::invalid_argument;
  }
  *degrees = state->motorPositions[motorIndex(port)];
  ++state->motorReads;
  return Status::ok;
}

Status readDigital(void* context, char port, bool* value) {
  HostState* state = static_cast<HostState*>(context);
  if (state == 0 || value == 0) {
    return Status::invalid_argument;
  }
  *value = state->digitalInputs[wireIndex(port)];
  return Status::ok;
}

Status writeDigital(void* context, char port, bool value) {
  HostState* state = static_cast<HostState*>(context);
  if (state == 0) {
    return Status::invalid_argument;
  }
  state->digitalOutputs[wireIndex(port)] = value;
  ++state->digitalWrites;
  return Status::ok;
}

Status readAnalog(void* context, char port, int32_t* value) {
  HostState* state = static_cast<HostState*>(context);
  if (state == 0 || value == 0) {
    return Status::invalid_argument;
  }
  *value = state->analogInputs[wireIndex(port)];
  return Status::ok;
}

Status readEncoder(void* context, char, char, int32_t* value) {
  HostState* state = static_cast<HostState*>(context);
  if (state == 0 || value == 0) {
    return Status::invalid_argument;
  }
  *value = state->encoderCounts;
  return Status::ok;
}

Status readSensor(void* context, int8_t, SensorKind,
                  SensorProperty property, uint8_t, float* value) {
  HostState* state = static_cast<HostState*>(context);
  if (state == 0 || value == 0) {
    return Status::invalid_argument;
  }
  *value = state->sensorValues[propertyIndex(property)];
  ++state->sensorReads;
  return Status::ok;
}

Status calibrateSensor(void* context, int8_t, SensorKind) {
  HostState* state = static_cast<HostState*>(context);
  if (state == 0) {
    return Status::invalid_argument;
  }
  ++state->sensorCalibrations;
  return Status::ok;
}

Status readAxis(void* context, uint8_t, ControllerAxis, float* value) {
  HostState* state = static_cast<HostState*>(context);
  if (state == 0 || value == 0) {
    return Status::invalid_argument;
  }
  *value = state->controllerAxis;
  return Status::ok;
}

Status readButton(void* context, uint8_t, ControllerButtonId, bool* value) {
  HostState* state = static_cast<HostState*>(context);
  if (state == 0 || value == 0) {
    return Status::invalid_argument;
  }
  *value = state->controllerButton;
  ++state->buttonCalls;
  return Status::ok;
}

Status rumble(void* context, uint8_t, const char*) {
  HostState* state = static_cast<HostState*>(context);
  if (state == 0) {
    return Status::invalid_argument;
  }
  ++state->rumbleCalls;
  return Status::ok;
}

Status controllerConnected(void* context, uint8_t, bool* value) {
  HostState* state = static_cast<HostState*>(context);
  if (state == 0 || value == 0) {
    return Status::invalid_argument;
  }
  *value = state->controllerConnected;
  return Status::ok;
}

Status radioConnected(void* context, bool* value) {
  HostState* state = static_cast<HostState*>(context);
  if (state == 0 || value == 0) {
    return Status::invalid_argument;
  }
  *value = state->radioConnected;
  return Status::ok;
}

Status serialRead(void* context, char* buffer, uint16_t capacity,
                  uint16_t* bytesRead) {
  HostState* state = static_cast<HostState*>(context);
  if (state == 0 || buffer == 0 || bytesRead == 0) {
    return Status::invalid_argument;
  }
  *bytesRead = 0;
  if (!state->serialInputPending) {
    return Status::ok;
  }
  if (state->serialInputLength > capacity) {
    return Status::capacity_exceeded;
  }
  for (uint16_t i = 0; i < state->serialInputLength; ++i) {
    buffer[i] = state->serialInput[i];
  }
  *bytesRead = state->serialInputLength;
  state->serialInputPending = false;
  return Status::ok;
}

Status serialWrite(void* context, const char* buffer, uint16_t length) {
  HostState* state = static_cast<HostState*>(context);
  if (state == 0 || buffer == 0 ||
      length > sizeof(state->serialOutput) - state->serialOutputLength) {
    return Status::capacity_exceeded;
  }
  for (uint16_t i = 0; i < length; ++i) {
    state->serialOutput[state->serialOutputLength++] = buffer[i];
  }
  return Status::ok;
}

bool storagePresent(void* context) {
  HostState* state = static_cast<HostState*>(context);
  return state != 0 && state->storagePresent;
}

Status storageAppend(void* context, const char* buffer, uint16_t length) {
  HostState* state = static_cast<HostState*>(context);
  if (state == 0 || buffer == 0) {
    return Status::invalid_argument;
  }
  if (state->storageCount ==
      doonos::telemetry::Protocol::kRecordCapacity) {
    return Status::capacity_exceeded;
  }
  if (length > doonos::telemetry::Protocol::kMaxLineBytes) {
    return Status::capacity_exceeded;
  }
  const uint8_t index = state->storageCount++;
  state->storageLengths[index] = length;
  for (uint16_t i = 0; i < length; ++i) {
    state->storageRecords[index][i] = buffer[i];
  }
  ++state->storageWrites;
  return Status::ok;
}

Status storageReadRecord(void* context, char* buffer, uint16_t capacity,
                         uint16_t* length) {
  HostState* state = static_cast<HostState*>(context);
  if (state == 0 || buffer == 0 || length == 0) {
    return Status::invalid_argument;
  }
  *length = 0;
  if (state->storageReadIndex >= state->storageCount) {
    return Status::ok;
  }
  const uint16_t recordLength =
      state->storageLengths[state->storageReadIndex];
  if (recordLength > capacity) {
    return Status::capacity_exceeded;
  }
  for (uint16_t i = 0; i < recordLength; ++i) {
    buffer[i] = state->storageRecords[state->storageReadIndex][i];
  }
  *length = recordLength;
  ++state->storageReadIndex;
  ++state->storageReads;
  return Status::ok;
}

Status triggerAction(void* context) {
  HostState* state = static_cast<HostState*>(context);
  if (state == 0) {
    return Status::invalid_argument;
  }
  ++state->triggerActions;
  return Status::ok;
}

bool hasPrefix(const char* buffer, uint16_t length, const char* prefix) {
  uint16_t index = 0;
  while (prefix[index] != '\0') {
    if (index >= length || buffer[index] != prefix[index]) {
      return false;
    }
    ++index;
  }
  return true;
}

}

int testPidAndFeedforward() {
  using namespace doonos::control;
  const Gains gains = {1.0f, 0.0f, 0.0f, 1.0f, 1.0f,
                       1.0f, 1.0f, 1.0f};
  PIDController controller(gains);
  float output = 0.0f;
  CHECK(controller.calculate(2.0f, 1.0f, 0.1f, 3.0f, 4.0f, -1.0f,
                             &output) == Status::ok);
  CHECK(output == 10.0f);
  CHECK(controller.positionError() == 1.0f);
  CHECK(controller.calculate(2.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                             &output) == Status::invalid_argument);
  CHECK(controller.setOutputRange(-2.0f, 2.0f) == Status::ok);
  CHECK(controller.calculate(2.0f, 1.0f, 0.1f, 3.0f, 4.0f, -1.0f,
                             &output) == Status::ok);
  CHECK(output == 2.0f);
  return 0;
}

int testMotorGroupServoFollower(HostState* state) {
  using namespace doonos;
  const MotorIO io = {state, configureMotor, writeMotor, readMotor};
  CHECK(hardware::installMotorIO(&io) == Status::ok);
  {
    hardware::Motor invalid(22, hardware::Gearset::green,
                            hardware::MotorType::standard_11w);
    const uint16_t readsBefore = state->motorReads;
    const uint16_t configuresBefore = state->motorConfigures;
    const uint16_t writesBefore = state->motorWrites;
    float position = 0.0f;
    CHECK(invalid.position(&position) == Status::invalid_argument);
    CHECK(invalid.periodicUpdate(0.01f) == Status::invalid_argument);
    CHECK(state->motorReads == readsBefore);
    CHECK(state->motorConfigures == configuresBefore);
    CHECK(state->motorWrites == writesBefore);
  }
  {
    hardware::Motor leader(1, hardware::Gearset::green,
                           hardware::MotorType::standard_11w);
    hardware::Motor follower(-2, hardware::Gearset::green,
                             hardware::MotorType::standard_11w);
    hardware::MotorGroup group;
    CHECK(group.add(leader) == Status::ok);
    CHECK(group.add(leader) == Status::ok);
    CHECK(group.size() == 1);
    CHECK(leader.setSlewRate(1000.0f) == Status::ok);
    CHECK(follower.setSlewRate(1000.0f) == Status::ok);
    CHECK(follower.follow(leader, true) == Status::ok);
    CHECK(group.setVoltage(5000.0f) == Status::ok);
    CHECK(scheduler().runOnce(0.1f) == Status::ok);
    CHECK(state->motorVoltages[1] == 100.0f);
    CHECK(state->motorVoltages[2] == -100.0f);
    CHECK(state->motorConfigured[1]);
    CHECK(state->motorConfigured[2]);
    CHECK(group.stop() == Status::ok);
    CHECK(group.size() == 1);
  }
  {
    const control::Gains gains = {10.0f, 0.0f, 0.0f, 0.0f,
                                  0.0f, 0.0f, 0.0f, 1.0f};
    hardware::ServoMotor servo(4, hardware::Gearset::red,
                               hardware::MotorType::standard_5_5w, gains);
    CHECK(servo.setSoftLimits(0.0f, 90.0f) == Status::ok);
    CHECK(servo.setMoveRate(100.0f) == Status::ok);
    CHECK(servo.setTargetPosition(30.0f) == Status::ok);
    CHECK(servo.setTargetPosition(100.0f) == Status::invalid_argument);
    CHECK(servo.periodicUpdate(0.1f) == Status::ok);
    CHECK(state->motorVoltages[4] == 101.0f);
    float measured = -1.0f;
    CHECK(servo.measuredPosition(&measured) == Status::ok);
    CHECK(measured == 0.0f);
    CHECK(!servo.atTarget());
  }
  {
    const control::Gains gains = {2.0f, 0.0f, 0.0f, 0.0f,
                                  0.0f, 0.0f, 0.0f, 0.0f};
    hardware::ServoMotor leader(5, hardware::Gearset::blue,
                                hardware::MotorType::standard_11w, gains);
    hardware::ServoMotor follower(6, hardware::Gearset::blue,
                                  hardware::MotorType::standard_11w, gains);
    CHECK(leader.setTargetPosition(20.0f) == Status::ok);
    CHECK(follower.follow(leader, false, hardware::FollowMode::setpoint) ==
          Status::ok);
    CHECK(scheduler().runOnce(0.01f) == Status::ok);
    CHECK(state->motorVoltages[5] == 40.0f);
    CHECK(state->motorVoltages[6] == 40.0f);
  }
  return 0;
}

int testThreeWireAndTriggers(HostState* state) {
  using namespace doonos;
  const hardware::ThreeWireIO io = {
      state, readDigital, writeDigital, readAnalog, readEncoder};
  CHECK(hardware::installThreeWireIO(&io) == Status::ok);
  state->digitalInputs[1] = true;
  state->analogInputs[2] = 512;
  state->encoderCounts = 1234;
  hardware::DigitalInput digital('B');
  bool value = false;
  CHECK(digital.read(&value) == Status::ok && value);
  CHECK(digital.read(0) == Status::invalid_argument);
  CHECK(hardware::DigitalInput('I').read(&value) ==
        Status::invalid_argument);
  hardware::AnalogInput analog('C');
  int32_t analogValue = 0;
  CHECK(analog.read(&analogValue) == Status::ok && analogValue == 512);
  hardware::LimitSwitch normallyClosed('B', true);
  CHECK(normallyClosed.pressed(&value) == Status::ok && !value);
  hardware::QuadratureEncoder encoder('D', 'E');
  int32_t counts = 0;
  CHECK(encoder.counts(&counts) == Status::ok && counts == 1234);
  CHECK(hardware::QuadratureEncoder('D', 'D').counts(&counts) ==
        Status::invalid_argument);
  hardware::DigitalOutput output('F');
  CHECK(output.set(true) == Status::ok && output.value());
  CHECK(state->digitalOutputs[5]);

  state->controllerButton = false;
  hardware::ControllerIO controllerIO = {
      state, readAxis, readButton, rumble, controllerConnected};
  CHECK(hardware::installControllerIO(&controllerIO) == Status::ok);
  hardware::Controller controller(1);
  hardware::Solenoid solenoid('A', 0.02f);
  CHECK(solenoid.extended(&value) == Status::not_configured);
  CHECK(solenoid.bindToggle(controller.a.input()) == Status::ok);
  Trigger left(BooleanInput{state, [](void* context, bool* pressed) -> Status {
    if (context == 0 || pressed == 0) {
      return Status::invalid_argument;
    }
    *pressed = static_cast<HostState*>(context)->controllerButton;
    return Status::ok;
  }}, 0.02f);
  Trigger right(BooleanInput{state, [](void* context, bool* pressed) -> Status {
    if (context == 0 || pressed == 0) {
      return Status::invalid_argument;
    }
    *pressed = static_cast<HostState*>(context)->digitalInputs[2];
    return Status::ok;
  }}, 0.02f);
  Trigger combined(BooleanInput{0, 0}, 0.0f);
  CHECK(left.onTrue(triggerAction, state) == Status::ok);
  CHECK(combined.setAllOf(left, right) == Status::ok);
  CHECK(combined.onTrue(triggerAction, state) == Status::ok);
  state->digitalInputs[2] = true;
  state->controllerButton = true;
  CHECK(scheduler().runOnce(0.01f) == Status::ok);
  CHECK(scheduler().runOnce(0.01f) == Status::ok);
  CHECK(left.active() && right.active() && combined.active());
  CHECK(state->triggerActions == 2);
  CHECK(solenoid.extended(&value) == Status::ok && value);
  CHECK(state->digitalOutputs[0]);
  return 0;
}

int testSensorsControllerRadio(HostState* state) {
  using namespace doonos;
  state->sensorValues[static_cast<uint8_t>(SensorProperty::heading)] = 359.0f;
  state->sensorValues[static_cast<uint8_t>(SensorProperty::distance)] = 84.0f;
  state->sensorValues[static_cast<uint8_t>(SensorProperty::x)] = 12.0f;
  state->sensorValues[static_cast<uint8_t>(SensorProperty::object_count)] =
      2.0f;
  state->sensorValues[static_cast<uint8_t>(SensorProperty::object_x)] = 30.0f;
  state->controllerAxis = -25.0f;
  state->controllerButton = true;
  state->controllerConnected = true;
  state->radioConnected = false;
  const hardware::SensorIO sensorIO = {state, readSensor, calibrateSensor};
  const hardware::ControllerIO controllerIO = {
      state, readAxis, readButton, rumble, controllerConnected};
  const hardware::RadioLinkIO radioIO = {state, radioConnected};
  CHECK(hardware::installSensorIO(&sensorIO) == Status::ok);
  CHECK(hardware::installControllerIO(&controllerIO) == Status::ok);
  CHECK(hardware::installRadioLinkIO(&radioIO) == Status::ok);
  {
    hardware::InertialSensor invalidInertial(22);
    float heading = 0.0f;
    const uint16_t readsBefore = state->sensorReads;
    CHECK(invalidInertial.heading(&heading) == Status::invalid_argument);
    CHECK(state->sensorReads == readsBefore);
  }
  {
    hardware::InertialSensor inertial(8);
    CHECK(inertial.setContinuousInput(0.0f, 360.0f) == Status::ok);
    CHECK(inertial.setFilterAlpha(0.5f) == Status::ok);
    float heading = 0.0f;
    CHECK(inertial.heading(&heading) == Status::ok && heading == -1.0f);
    CHECK(scheduler().runOnce(0.01f) == Status::ok);
    state->sensorValues[static_cast<uint8_t>(SensorProperty::heading)] =
        20.0f;
    CHECK(scheduler().runOnce(0.01f) == Status::ok);
    CHECK(inertial.heading(&heading) == Status::ok && heading == 9.5f);
    CHECK(inertial.calibrate() == Status::ok);
  }
  hardware::DistanceSensor distance(11);
  float value = 0.0f;
  CHECK(distance.millimeters(&value) == Status::ok && value == 84.0f);
  hardware::GPSSensor gps(12);
  CHECK(gps.x(&value) == Status::ok && value == 12.0f);
  hardware::VisionSensor vision(13);
  CHECK(vision.objectCount(&value) == Status::ok && value == 2.0f);
  CHECK(vision.objectX(1, &value) == Status::ok && value == 30.0f);

  hardware::Controller controller(1);
  float axis = 0.0f;
  bool pressed = false;
  bool connected = false;
  CHECK(controller.axis(hardware::ControllerAxis::left_y, &axis) ==
        Status::ok);
  CHECK(axis == -25.0f);
  CHECK(controller.a.pressed(&pressed) == Status::ok && pressed);
  CHECK(controller.connected(&connected) == Status::ok && connected);
  CHECK(controller.rumble("..") == Status::ok);
  CHECK(state->rumbleCalls == 1);
  hardware::RadioLink radio;
  CHECK(radio.connected(&connected) == Status::ok && !connected);
  return 0;
}

int testTelemetry(HostState* state) {
  using namespace doonos;
  const hardware::MotorIO motorIO = {
      state, configureMotor, writeMotor, readMotor};
  CHECK(hardware::installMotorIO(&motorIO) == Status::ok);
  state->motorPositions[7] = 12.5f;
  const telemetry::IO io = {
      {state, serialRead, serialWrite},
      {state, storagePresent, storageAppend, storageReadRecord}};
  telemetry::Protocol protocol;
  CHECK(protocol.configure(io) == Status::ok);
  CHECK(!protocol.recording());
  CHECK(protocol.setRecording(true) == Status::ok);
  CHECK(protocol.recording());
  const control::Gains gains = {1.0f, 2.0f, 3.0f, 4.0f,
                                5.0f, 6.0f, 7.0f, 8.0f};
  hardware::ServoMotor servo(7, hardware::Gearset::green,
                             hardware::MotorType::standard_11w, gains);
  CHECK(servo.setTargetPosition(20.25f) == Status::ok);
  CHECK(servo.periodicUpdate(0.01f) == Status::ok);
  CHECK(protocol.attachMotor(17, servo) == Status::ok);
  CHECK(protocol.capture(17, 42) == Status::ok);
  CHECK(protocol.recordedCount() == 1);
  CHECK(state->storageCount == 1 && state->storageWrites == 1);
  CHECK(state->serialOutputLength > 0);
  CHECK(hasPrefix(state->serialOutput, state->serialOutputLength, "D1,S,17,0,42"));
  const char gainsLine[] =
      "D1,G,17,1000000,2000000,3000000,4000000,5000000,6000000,7000000,8000000";
  CHECK(protocol.processLine(gainsLine, sizeof(gainsLine) - 1) == Status::ok);
  CHECK(servo.controllerGains().kP == 1.0f);
  CHECK(servo.controllerGains().kG == 8.0f);
  const char invalidLine[] = "D1,G,17,1";
  const char unsupportedLine[] = "D1,X,17";
  CHECK(protocol.processLine(invalidLine, sizeof(invalidLine) - 1) ==
        Status::invalid_argument);
  CHECK(protocol.processLine(unsupportedLine, sizeof(unsupportedLine) - 1) ==
        Status::unsupported);
  CHECK(protocol.periodicUpdate(0.02f) == Status::ok);
  CHECK(protocol.recordedCount() == 2);
  CHECK(protocol.beginReplay() == Status::ok);
  bool emitted = false;
  CHECK(protocol.replayNext(&emitted) == Status::ok && emitted);
  CHECK(protocol.replayNext(&emitted) == Status::ok && emitted);
  CHECK(protocol.replayNext(&emitted) == Status::ok && !emitted);
  protocol.endReplay();
  state->storageReadIndex = 0;
  CHECK(protocol.beginStorageReplay() == Status::ok);
  CHECK(protocol.replayNext(&emitted) == Status::ok && emitted);
  CHECK(state->storageReads == 1);
  CHECK(protocol.replayNext(&emitted) == Status::ok && emitted);
  CHECK(protocol.replayNext(&emitted) == Status::ok && !emitted);
  protocol.endReplay();
  CHECK(protocol.setRecording(false) == Status::ok);
  return 0;
}

int testSimulation() {
  using namespace doonos;
  simulation::Simulation simulation;
  const hardware::MotorConfiguration configuration = {
      hardware::Gearset::green, hardware::MotorType::standard_11w,
      hardware::BrakeMode::coast, 0.0f, 0.0f};
  CHECK(simulation.motorIO.configure(simulation.motorIO.context, 3,
                                    &configuration) == Status::ok);
  CHECK(simulation.motorIO.writeVoltage(simulation.motorIO.context, 3,
                                       6000.0f) == Status::ok);
  CHECK(simulation.step(0.5f) == Status::ok);
  float position = 0.0f;
  CHECK(simulation.motorIO.readPosition(simulation.motorIO.context, 3,
                                       &position) == Status::ok);
  CHECK(position == 90.0f);
  CHECK(simulation.setMotorPosition(-3, 10.0f) == Status::ok);
  CHECK(simulation.motorPosition(-3, &position) == Status::ok);
  CHECK(position == 10.0f);
  CHECK(simulation.setSensorValue(8, hardware::SensorKind::inertial,
                                 hardware::SensorProperty::heading, 0,
                                 45.0f) == Status::ok);
  CHECK(simulation.sensorIO.read(simulation.sensorIO.context, 8,
                                hardware::SensorKind::inertial,
                                hardware::SensorProperty::heading, 0,
                                &position) == Status::ok);
  CHECK(position == 45.0f);
  CHECK(simulation.setSensorValue(8, hardware::SensorKind::vision,
                                 hardware::SensorProperty::object_x, 2,
                                 17.0f) == Status::ok);
  CHECK(simulation.sensorValue(8, hardware::SensorKind::vision,
                               hardware::SensorProperty::object_x, 2,
                               &position) == Status::ok);
  CHECK(position == 17.0f);
  CHECK(simulation.setDigital('A', true) == Status::ok);
  CHECK(simulation.setAnalog('B', 321) == Status::ok);
  CHECK(simulation.setEncoder('C', 'D', 456) == Status::ok);
  bool digital = false;
  int32_t integer = 0;
  CHECK(simulation.threeWireIO.readDigital(
            simulation.threeWireIO.context, 'A', &digital) == Status::ok);
  CHECK(digital);
  CHECK(simulation.threeWireIO.readAnalog(
            simulation.threeWireIO.context, 'B', &integer) == Status::ok);
  CHECK(integer == 321);
  CHECK(simulation.threeWireIO.readEncoder(
            simulation.threeWireIO.context, 'C', 'D', &integer) ==
        Status::ok);
  CHECK(integer == 456);
  CHECK(simulation.step(0.0f) == Status::invalid_argument);
  simulation.reset();
  CHECK(simulation.motorPosition(3, &position) == Status::ok);
  CHECK(position == 0.0f);
  return 0;
}

int testReadOnlyDiagnostics(HostState* state) {
  using namespace doonos;
  const hardware::MotorIO motorIO = {
      state, configureMotor, writeMotor, readMotor};
  const hardware::SensorIO sensorIO = {state, readSensor, calibrateSensor};
  const hardware::ThreeWireIO threeWireIO = {
      state, readDigital, writeDigital, readAnalog, readEncoder};
  const uint16_t writesBefore = state->motorWrites;
  const uint16_t configsBefore = state->motorConfigures;
  const uint16_t digitalWritesBefore = state->digitalWrites;
  const uint16_t calibrationsBefore = state->sensorCalibrations;
  simulation::DiagnosticReport report = {};
  CHECK(simulation::diagnoseIO(&motorIO, &sensorIO, &threeWireIO, &report) ==
        Status::ok);
  CHECK(report.ok());
  CHECK(report.safeForHardwareReadOnly());
  CHECK(state->motorWrites == writesBefore);
  CHECK(state->motorConfigures == configsBefore);
  CHECK(state->digitalWrites == digitalWritesBefore);
  CHECK(state->sensorCalibrations == calibrationsBefore);
  CHECK(simulation::diagnoseSensorIO(
            &sensorIO, 8, hardware::SensorKind::inertial,
            hardware::SensorProperty::heading, &report) == Status::ok);
  CHECK(report.count == 2 && report.ok());
  CHECK(simulation::diagnoseMotorIO(0, 1, &report) == Status::ok);
  CHECK(!report.ok());
  CHECK(!report.safeForHardwareReadOnly());
  return 0;
}

int testRuntimeCheckpoints() {
  using namespace doonos;
  RuntimeTestState state = {};
  RuntimeHooks hooks = {&state, runtimeShouldRun, runtimeYield, runtimeNow,
                        runtimeSafeIdle};
  RuntimeHooks incompleteHooks = {&state, runtimeShouldRun, runtimeYield,
                                  runtimeNow, 0};
  CHECK(configureRuntime(incompleteHooks) == Status::invalid_argument);
  CHECK(configureRuntime(hooks) == Status::ok);
  {
    RuntimeCheckpointTask task(&state, kRuntimeCheckpointLimitMilliseconds,
                               true);
    CHECK(scheduler().registerTask(&task) == Status::ok);
    CHECK(runBackgroundLoop() == Status::ok);
    scheduler().unregisterTask(&task);
  }
  CHECK(state.yields == 2);
  CHECK(state.idleCalls == 1 && state.idleReason == Status::ok);

  state = RuntimeTestState();
  CHECK(configureRuntime(hooks) == Status::ok);
  {
    RuntimeCheckpointTask task(&state,
                               kRuntimeCheckpointLimitMilliseconds + 1,
                               false);
    CHECK(scheduler().registerTask(&task) == Status::ok);
    CHECK(runBackgroundLoop() == Status::device_error);
    scheduler().unregisterTask(&task);
  }
  CHECK(state.yields == 0);
  CHECK(state.idleCalls == 1 && state.idleReason == Status::device_error);
  return 0;
}

int main() {
  HostState state = {};
  state.storagePresent = true;
  int result = testPidAndFeedforward();
  if (result != 0) {
    return result;
  }
  result = testMotorGroupServoFollower(&state);
  if (result != 0) {
    return result;
  }
  result = testThreeWireAndTriggers(&state);
  if (result != 0) {
    return result;
  }
  result = testSensorsControllerRadio(&state);
  if (result != 0) {
    return result;
  }
  result = testTelemetry(&state);
  if (result != 0) {
    return result;
  }
  result = testSimulation();
  if (result != 0) {
    return result;
  }
  result = testReadOnlyDiagnostics(&state);
  if (result != 0) {
    return result;
  }
  return testRuntimeCheckpoints();
}
