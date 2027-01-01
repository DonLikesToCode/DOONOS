#include "doonos.h"

#include <string.h>

#define CHECK(value)               \
  do {                             \
    if (!(value)) return __LINE__; \
  } while (false)

namespace {

struct PortInput {
  doonos::simulation::Simulation* simulation;
  char port;
};

struct TelemetryState {
  char serialOutput[2048];
  uint16_t serialOutputLength;
  char serialInput[doonos::telemetry::Protocol::kReadCapacity];
  uint16_t serialInputLength;
  char storage[2048];
  uint16_t storageLength;
  uint16_t storageReadOffset;
};

doonos::Status readPort(void* context, bool* value) {
  PortInput* input = static_cast<PortInput*>(context);
  return input->simulation->digital(input->port, value);
}

doonos::Status countAction(void* context) {
  ++*static_cast<uint8_t*>(context);
  return doonos::Status::ok;
}

doonos::Status serialRead(void* context, char* buffer, uint16_t capacity,
                          uint16_t* bytesRead) {
  TelemetryState* state = static_cast<TelemetryState*>(context);
  if (buffer == 0 || bytesRead == 0 || capacity < state->serialInputLength) {
    return doonos::Status::invalid_argument;
  }
  for (uint16_t i = 0; i < state->serialInputLength; ++i) {
    buffer[i] = state->serialInput[i];
  }
  *bytesRead = state->serialInputLength;
  state->serialInputLength = 0;
  return doonos::Status::ok;
}

doonos::Status serialWrite(void* context, const char* buffer,
                           uint16_t length) {
  TelemetryState* state = static_cast<TelemetryState*>(context);
  if (buffer == 0 || length >= sizeof(state->serialOutput) -
                                   state->serialOutputLength) {
    return doonos::Status::capacity_exceeded;
  }
  for (uint16_t i = 0; i < length; ++i) {
    state->serialOutput[state->serialOutputLength++] = buffer[i];
  }
  state->serialOutput[state->serialOutputLength] = '\0';
  return doonos::Status::ok;
}

bool storagePresent(void*) {
  return true;
}

doonos::Status storageAppend(void* context, const char* buffer,
                             uint16_t length) {
  TelemetryState* state = static_cast<TelemetryState*>(context);
  if (buffer == 0 || length > sizeof(state->storage) - state->storageLength) {
    return doonos::Status::capacity_exceeded;
  }
  for (uint16_t i = 0; i < length; ++i) {
    state->storage[state->storageLength++] = buffer[i];
  }
  return doonos::Status::ok;
}

doonos::Status storageReadRecord(void* context, char* buffer,
                                 uint16_t capacity, uint16_t* length) {
  TelemetryState* state = static_cast<TelemetryState*>(context);
  if (buffer == 0 || length == 0) {
    return doonos::Status::invalid_argument;
  }
  if (state->storageReadOffset == state->storageLength) {
    *length = 0;
    return doonos::Status::ok;
  }
  uint16_t recordLength = 0;
  while (state->storageReadOffset + recordLength < state->storageLength &&
         state->storage[state->storageReadOffset + recordLength] != '\n') {
    ++recordLength;
  }
  if (state->storageReadOffset + recordLength < state->storageLength) {
    ++recordLength;
  }
  if (recordLength > capacity) {
    return doonos::Status::capacity_exceeded;
  }
  for (uint16_t i = 0; i < recordLength; ++i) {
    buffer[i] = state->storage[state->storageReadOffset + i];
  }
  state->storageReadOffset =
      static_cast<uint16_t>(state->storageReadOffset + recordLength);
  *length = recordLength;
  return doonos::Status::ok;
}

}

int main() {
  using namespace doonos;
  using namespace doonos::hardware;

  simulation::Simulation simulation;
  CHECK(installMotorIO(&simulation.motorIO) == Status::ok);
  CHECK(installSensorIO(&simulation.sensorIO) == Status::ok);
  CHECK(installThreeWireIO(&simulation.threeWireIO) == Status::ok);

  CHECK(simulation.step(0.0f) == Status::invalid_argument);
  CHECK(simulation.setMotorPosition(0, 0.0f) == Status::invalid_argument);
  CHECK(simulation.setMotorPosition(22, 0.0f) == Status::invalid_argument);
  CHECK(simulation.setSensorValue(22, SensorKind::inertial,
                                 SensorProperty::heading, 0, 1.0f) ==
        Status::invalid_argument);
  CHECK(simulation.setDigital('I', true) == Status::invalid_argument);
  CHECK(simulation.setEncoder('A', 'A', 1) == Status::invalid_argument);
  CHECK(simulation.motorIO.writeVoltage(simulation.motorIO.context, 21,
                                        20000.0f) == Status::ok);
  float clampedMotorVoltage = 0.0f;
  CHECK(simulation.motorVoltage(21, &clampedMotorVoltage) == Status::ok);
  CHECK(clampedMotorVoltage == config::kMaximumMotorVoltageMillivolts);

  CHECK(simulation.setDigital('A', false) == Status::ok);
  CHECK(simulation.setDigital('B', false) == Status::ok);
  CHECK(simulation.setDigital('C', true) == Status::ok);
  CHECK(simulation.setAnalog('D', 731) == Status::ok);
  CHECK(simulation.setEncoder('E', 'F', 1234) == Status::ok);

  DigitalInput digitalInput('C');
  bool digitalValue = false;
  CHECK(digitalInput.read(&digitalValue) == Status::ok);
  CHECK(digitalValue);
  DigitalOutput digitalOutput('G');
  CHECK(digitalOutput.set(true) == Status::ok);
  CHECK(simulation.digital('G', &digitalValue) == Status::ok);
  CHECK(digitalValue);
  AnalogInput analogInput('D');
  int32_t analogValue = 0;
  CHECK(analogInput.read(&analogValue) == Status::ok);
  CHECK(analogValue == 731);
  QuadratureEncoder encoder('E', 'F');
  int32_t encoderValue = 0;
  CHECK(encoder.counts(&encoderValue) == Status::ok);
  CHECK(encoderValue == 1234);

  CHECK(simulation.setSensorValue(8, SensorKind::inertial,
                                 SensorProperty::heading, 0, 80.0f) ==
        Status::ok);

  const control::Gains gains = {10.0f, 0.0f, 0.0f, 0.0f,
                                0.0f, 0.0f, 0.0f, 0.0f};
  ServoMotor servo(1, Gearset::green, MotorType::standard_11w, gains);
  ServoMotor servoFollower(2, Gearset::green, MotorType::standard_11w, gains);
  Motor outputFollower(3, Gearset::green, MotorType::standard_11w);
  CHECK(servo.setSoftLimits(-90.0f, 90.0f) == Status::ok);
  CHECK(servo.setMoveRate(20.0f) == Status::ok);
  CHECK(servo.setControllerTolerance(0.1f, 1.0f) == Status::ok);
  CHECK(servo.setTargetPosition(20.0f) == Status::ok);
  CHECK(servoFollower.setMoveRate(20.0f) == Status::ok);
  CHECK(servoFollower.follow(servo, false, FollowMode::setpoint) == Status::ok);
  CHECK(outputFollower.follow(servo, true, FollowMode::output) == Status::ok);

  InertialSensor inertial(8);
  CHECK(inertial.setContinuousInput(0.0f, 360.0f) == Status::ok);
  CHECK(inertial.setFilterAlpha(0.5f) == Status::ok);

  PortInput leftPort = {&simulation, 'A'};
  PortInput rightPort = {&simulation, 'B'};
  Trigger left(BooleanInput{&leftPort, readPort}, 0.02f);
  Trigger right(BooleanInput{&rightPort, readPort}, 0.02f);
  Trigger both(BooleanInput{0, 0}, 0.02f);
  uint8_t triggerActions = 0;
  CHECK(both.setAllOf(left, right) == Status::ok);
  CHECK(both.onTrue(countAction, &triggerActions) == Status::ok);

  TelemetryState telemetryState = {};
  telemetry::IO telemetryIO = {
      {&telemetryState, serialRead, serialWrite},
      {&telemetryState, storagePresent, storageAppend, storageReadRecord}};
  telemetry::Protocol protocol;
  CHECK(protocol.configure(telemetryIO) == Status::ok);
  CHECK(protocol.attachMotor(7, servo) == Status::ok);
  CHECK(protocol.registerWithScheduler() == Status::ok);
  CHECK(protocol.setRecording(true) == Status::ok);

  CHECK(scheduler().runOnce(0.01f) == Status::ok);
  CHECK(simulation.step(0.01f) == Status::ok);
  float heading = 0.0f;
  CHECK(inertial.heading(&heading) == Status::ok);
  CHECK(heading == 80.0f);
  CHECK(triggerActions == 0);

  CHECK(simulation.setSensorValue(8, SensorKind::inertial,
                                 SensorProperty::heading, 0, 120.0f) ==
        Status::ok);
  CHECK(simulation.setDigital('A', true) == Status::ok);
  CHECK(simulation.setDigital('B', true) == Status::ok);
  CHECK(scheduler().runOnce(0.01f) == Status::ok);
  CHECK(simulation.step(0.01f) == Status::ok);
  CHECK(inertial.heading(&heading) == Status::ok);
  CHECK(heading == 100.0f);
  CHECK(triggerActions == 0);
  CHECK(scheduler().runOnce(0.01f) == Status::ok);
  CHECK(simulation.step(0.01f) == Status::ok);
  CHECK(inertial.heading(&heading) == Status::ok);
  CHECK(heading == 110.0f);
  CHECK(triggerActions == 0);
  CHECK(scheduler().runOnce(0.01f) == Status::ok);
  CHECK(simulation.step(0.01f) == Status::ok);
  CHECK(triggerActions == 1);

  CHECK(inertial.heading(&heading) == Status::ok);
  CHECK(heading == 115.0f);
  float mainVoltage = 0.0f;
  float setpointVoltage = 0.0f;
  float followerVoltage = 0.0f;
  CHECK(simulation.motorVoltage(1, &mainVoltage) == Status::ok);
  CHECK(simulation.motorVoltage(2, &setpointVoltage) == Status::ok);
  CHECK(simulation.motorVoltage(3, &followerVoltage) == Status::ok);
  CHECK(mainVoltage == setpointVoltage);
  CHECK(followerVoltage == -mainVoltage);

  float simulatedPosition = 0.0f;
  CHECK(simulation.motorPosition(1, &simulatedPosition) == Status::ok);
  CHECK(simulatedPosition > 0.0f);

  simulation::DiagnosticReport diagnostics = {};
  CHECK(simulation::diagnoseIO(&simulation.motorIO, &simulation.sensorIO,
                               &simulation.threeWireIO, &diagnostics) ==
        Status::ok);
  CHECK(diagnostics.ok());
  CHECK(diagnostics.safeForHardwareReadOnly());

  CHECK(protocol.recordedCount() == 4);
  CHECK(telemetryState.storageLength > 0);
  CHECK(telemetryState.serialOutputLength > 0);
  CHECK(strstr(telemetryState.serialOutput, "D1,S,7,") != 0);

  const char gainsCommand[] = "D1,G,7,25000000,0,0,0,0,0,0,0\n";
  for (uint16_t i = 0; i < sizeof(gainsCommand) - 1; ++i) {
    telemetryState.serialInput[i] = gainsCommand[i];
  }
  telemetryState.serialInputLength =
      static_cast<uint16_t>(sizeof(gainsCommand) - 1);
  CHECK(scheduler().runOnce(0.01f) == Status::ok);
  CHECK(servo.controllerGains().kP == 25.0f);
  CHECK(protocol.recordedCount() == 5);

  telemetryState.serialOutputLength = 0;
  telemetryState.serialOutput[0] = '\0';
  telemetryState.storageReadOffset = 0;
  CHECK(protocol.beginStorageReplay() == Status::ok);
  bool emitted = false;
  CHECK(protocol.replayNext(&emitted) == Status::ok);
  CHECK(emitted);
  CHECK(telemetryState.serialOutputLength > 0);
  CHECK(strstr(telemetryState.serialOutput, "D1,S,7,") != 0);
  protocol.endReplay();
  protocol.setRecording(false);
  protocol.unregisterFromScheduler();

  return 0;
}
