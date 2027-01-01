#include "doonos/simulation.hpp"

namespace doonos {
namespace simulation {
namespace {

const float kMaximumVoltageMillivolts = 12000.0f;
const float kMaximumMotorDegreesPerSecond = 360.0f;

bool finite(float value) {
  return __builtin_isfinite(value);
}

float clamp(float value, float minimum, float maximum) {
  if (value < minimum) {
    return minimum;
  }
  if (value > maximum) {
    return maximum;
  }
  return value;
}

void clearReport(DiagnosticReport* report) {
  if (report == 0) {
    return;
  }
  report->count = 0;
  for (uint8_t i = 0; i < DiagnosticReport::kCapacity; ++i) {
    report->entries[i].kind = DiagnosticKind::motor_read_position;
    report->entries[i].severity = DiagnosticSeverity::healthy;
    report->entries[i].status = Status::ok;
    report->entries[i].signedPort = 0;
    report->entries[i].threeWirePort = '\0';
  }
}

Status addDiagnostic(DiagnosticReport* report, DiagnosticKind kind,
                     DiagnosticSeverity severity, Status status,
                     int8_t signedPort = 0, char threeWirePort = '\0') {
  if (report == 0) {
    return Status::invalid_argument;
  }
  if (report->count >= DiagnosticReport::kCapacity) {
    return Status::capacity_exceeded;
  }
  DiagnosticEntry& entry = report->entries[report->count++];
  entry.kind = kind;
  entry.severity = severity;
  entry.status = status;
  entry.signedPort = signedPort;
  entry.threeWirePort = threeWirePort;
  return Status::ok;
}

}

bool DiagnosticReport::ok() const {
  for (uint8_t i = 0; i < count; ++i) {
    if (entries[i].severity != DiagnosticSeverity::healthy &&
        entries[i].severity != DiagnosticSeverity::unsupported) {
      return false;
    }
  }
  return true;
}

bool DiagnosticReport::safeForHardwareReadOnly() const {
  for (uint8_t i = 0; i < count; ++i) {
    if (entries[i].kind == DiagnosticKind::motor_write_voltage ||
        entries[i].kind == DiagnosticKind::motor_configure ||
        entries[i].kind == DiagnosticKind::sensor_calibrate ||
        entries[i].kind == DiagnosticKind::three_wire_write_digital) {
      continue;
    }
    if (entries[i].severity != DiagnosticSeverity::healthy) {
      return false;
    }
  }
  return true;
}

Simulation::Simulation()
    : motorIO{this, motorConfigure, motorWriteVoltage, motorReadPosition},
      sensorIO{this, sensorRead, sensorCalibrate},
      threeWireIO{this, threeWireReadDigital, threeWireWriteDigital,
                  threeWireReadAnalog, threeWireReadEncoder},
      motorPositions_{},
      motorVoltages_{},
      motorConfigurations_{},
      motorConfigured_{},
      sensorValues_{},
      visionX_{},
      visionY_{},
      digitalValues_{},
      analogValues_{},
      encoderValues_{} {}

Status Simulation::step(float dt) {
  if (!finite(dt) || dt <= 0.0f) {
    return Status::invalid_argument;
  }
  for (uint8_t i = 0; i < kMaxMotorPorts; ++i) {
    const float normalized = clamp(motorVoltages_[i],
                                    -kMaximumVoltageMillivolts,
                                    kMaximumVoltageMillivolts) /
                             kMaximumVoltageMillivolts;
    motorPositions_[i] += normalized * kMaximumMotorDegreesPerSecond * dt;
  }
  return Status::ok;
}

Status Simulation::setMotorPosition(int8_t signedPort, float degrees) {
  if (!validMotorPort(signedPort) || !finite(degrees)) {
    return Status::invalid_argument;
  }
  motorPositions_[motorIndex(signedPort)] =
      signedPort < 0 ? -degrees : degrees;
  return Status::ok;
}

Status Simulation::motorPosition(int8_t signedPort, float* degrees) const {
  if (!validMotorPort(signedPort) || degrees == 0) {
    return Status::invalid_argument;
  }
  const float direction = signedPort < 0 ? -1.0f : 1.0f;
  *degrees = direction * motorPositions_[motorIndex(signedPort)];
  return Status::ok;
}

Status Simulation::motorVoltage(int8_t signedPort,
                                float* millivolts) const {
  if (!validMotorPort(signedPort) || millivolts == 0) {
    return Status::invalid_argument;
  }
  *millivolts = motorVoltages_[motorIndex(signedPort)];
  return Status::ok;
}

Status Simulation::setSensorValue(int8_t port, SensorKind kind,
                                  SensorProperty property,
                                  uint8_t objectIndex, float value) {
  if (!validSmartPort(port) || !validProperty(property) || !finite(value)) {
    return Status::invalid_argument;
  }
  (void)kind;
  if (property == SensorProperty::object_x) {
    if (objectIndex >= kVisionSlots) {
      return Status::invalid_argument;
    }
    visionX_[smartIndex(port) * kVisionSlots + objectIndex] = value;
    return Status::ok;
  }
  if (property == SensorProperty::object_y) {
    if (objectIndex >= kVisionSlots) {
      return Status::invalid_argument;
    }
    visionY_[smartIndex(port) * kVisionSlots + objectIndex] = value;
    return Status::ok;
  }
  sensorValues_[smartIndex(port) * kPropertySlots +
                propertyIndex(property)] = value;
  return Status::ok;
}

Status Simulation::sensorValue(int8_t port, SensorKind kind,
                               SensorProperty property,
                               uint8_t objectIndex, float* value) const {
  if (!validSmartPort(port) || !validProperty(property) || value == 0 ||
      ((property == SensorProperty::object_x ||
        property == SensorProperty::object_y) &&
       objectIndex >= kVisionSlots) ||
      (objectIndex != 0 &&
       property != SensorProperty::object_x &&
       property != SensorProperty::object_y)) {
    return Status::invalid_argument;
  }
  (void)kind;
  if (property == SensorProperty::object_x) {
    *value = visionX_[smartIndex(port) * kVisionSlots + objectIndex];
    return Status::ok;
  }
  if (property == SensorProperty::object_y) {
    *value = visionY_[smartIndex(port) * kVisionSlots + objectIndex];
    return Status::ok;
  }
  *value = sensorValues_[smartIndex(port) * kPropertySlots +
                         propertyIndex(property)];
  return Status::ok;
}

Status Simulation::setDigital(char port, bool value) {
  if (!validThreeWirePort(port)) {
    return Status::invalid_argument;
  }
  digitalValues_[threeWireIndex(port)] = value;
  return Status::ok;
}

Status Simulation::setAnalog(char port, int32_t value) {
  if (!validThreeWirePort(port)) {
    return Status::invalid_argument;
  }
  analogValues_[threeWireIndex(port)] = value;
  return Status::ok;
}

Status Simulation::setEncoder(char portA, char portB, int32_t counts) {
  if (!validThreeWirePort(portA) || !validThreeWirePort(portB) ||
      portA == portB) {
    return Status::invalid_argument;
  }
  encoderValues_[threeWireIndex(portA) * kMaxThreeWirePorts +
                 threeWireIndex(portB)] = counts;
  return Status::ok;
}

Status Simulation::digital(char port, bool* value) const {
  if (!validThreeWirePort(port) || value == 0) {
    return Status::invalid_argument;
  }
  *value = digitalValues_[threeWireIndex(port)];
  return Status::ok;
}

Status Simulation::analog(char port, int32_t* value) const {
  if (!validThreeWirePort(port) || value == 0) {
    return Status::invalid_argument;
  }
  *value = analogValues_[threeWireIndex(port)];
  return Status::ok;
}

Status Simulation::encoder(char portA, char portB, int32_t* counts) const {
  if (!validThreeWirePort(portA) || !validThreeWirePort(portB) ||
      portA == portB || counts == 0) {
    return Status::invalid_argument;
  }
  *counts = encoderValues_[threeWireIndex(portA) * kMaxThreeWirePorts +
                           threeWireIndex(portB)];
  return Status::ok;
}

void Simulation::reset() {
  for (uint8_t i = 0; i < kMaxMotorPorts; ++i) {
    motorPositions_[i] = 0.0f;
    motorVoltages_[i] = 0.0f;
    motorConfigured_[i] = false;
  }
  for (uint32_t i = 0; i < kMaxSmartPorts * kPropertySlots; ++i) {
    sensorValues_[i] = 0.0f;
  }
  for (uint32_t i = 0; i < kMaxSmartPorts * kVisionSlots; ++i) {
    visionX_[i] = 0.0f;
    visionY_[i] = 0.0f;
  }
  for (uint8_t i = 0; i < kMaxThreeWirePorts; ++i) {
    digitalValues_[i] = false;
    analogValues_[i] = 0;
  }
  for (uint32_t i = 0;
       i < kMaxThreeWirePorts * kMaxThreeWirePorts; ++i) {
    encoderValues_[i] = 0;
  }
}

Status Simulation::motorReadPosition(void* context, int8_t signedPort,
                                     float* degrees) {
  Simulation* simulation = static_cast<Simulation*>(context);
  if (simulation == 0) {
    return Status::invalid_argument;
  }
  return simulation->motorPosition(signedPort, degrees);
}

Status Simulation::motorWriteVoltage(void* context, int8_t signedPort,
                                     float millivolts) {
  Simulation* simulation = static_cast<Simulation*>(context);
  if (simulation == 0 || !finite(millivolts)) {
    return Status::invalid_argument;
  }
  if (!validMotorPort(signedPort)) {
    return Status::invalid_argument;
  }
  const float direction = signedPort < 0 ? -1.0f : 1.0f;
  simulation->motorVoltages_[motorIndex(signedPort)] =
      direction * clamp(millivolts, -kMaximumVoltageMillivolts,
                        kMaximumVoltageMillivolts);
  return Status::ok;
}

Status Simulation::motorConfigure(void* context, int8_t signedPort,
                                  const MotorConfiguration* configuration) {
  Simulation* simulation = static_cast<Simulation*>(context);
  if (simulation == 0 || configuration == 0 ||
      !validMotorPort(signedPort)) {
    return Status::invalid_argument;
  }
  const uint8_t index = motorIndex(signedPort);
  simulation->motorConfigurations_[index] = *configuration;
  simulation->motorConfigured_[index] = true;
  return Status::ok;
}

Status Simulation::sensorRead(void* context, int8_t port, SensorKind kind,
                              SensorProperty property,
                              uint8_t objectIndex, float* value) {
  Simulation* simulation = static_cast<Simulation*>(context);
  if (simulation == 0) {
    return Status::invalid_argument;
  }
  return simulation->sensorValue(port, kind, property, objectIndex, value);
}

Status Simulation::sensorCalibrate(void* context, int8_t port,
                                  SensorKind kind) {
  Simulation* simulation = static_cast<Simulation*>(context);
  if (simulation == 0 || !validSmartPort(port)) {
    return Status::invalid_argument;
  }
  (void)kind;
  for (uint8_t i = 0; i < kPropertySlots; ++i) {
    simulation->sensorValues_[smartIndex(port) * kPropertySlots + i] = 0.0f;
  }
  for (uint8_t i = 0; i < kVisionSlots; ++i) {
    simulation->visionX_[smartIndex(port) * kVisionSlots + i] = 0.0f;
    simulation->visionY_[smartIndex(port) * kVisionSlots + i] = 0.0f;
  }
  return Status::ok;
}

Status Simulation::threeWireReadDigital(void* context, char port,
                                        bool* value) {
  Simulation* simulation = static_cast<Simulation*>(context);
  if (simulation == 0) {
    return Status::invalid_argument;
  }
  return simulation->digital(port, value);
}

Status Simulation::threeWireWriteDigital(void* context, char port,
                                         bool value) {
  Simulation* simulation = static_cast<Simulation*>(context);
  if (simulation == 0) {
    return Status::invalid_argument;
  }
  return simulation->setDigital(port, value);
}

Status Simulation::threeWireReadAnalog(void* context, char port,
                                      int32_t* value) {
  Simulation* simulation = static_cast<Simulation*>(context);
  if (simulation == 0) {
    return Status::invalid_argument;
  }
  return simulation->analog(port, value);
}

Status Simulation::threeWireReadEncoder(void* context, char portA, char portB,
                                        int32_t* counts) {
  Simulation* simulation = static_cast<Simulation*>(context);
  if (simulation == 0) {
    return Status::invalid_argument;
  }
  return simulation->encoder(portA, portB, counts);
}

bool Simulation::validMotorPort(int8_t signedPort) {
  return signedPort != 0 && signedPort >= -21 && signedPort <= 21;
}

bool Simulation::validSmartPort(int8_t port) {
  return port >= 1 && port <= 21;
}

bool Simulation::validThreeWirePort(char port) {
  return port >= 'A' && port <= 'H';
}

bool Simulation::validProperty(SensorProperty property) {
  return propertyIndex(property) < kPropertySlots;
}

uint8_t Simulation::propertyIndex(SensorProperty property) {
  switch (property) {
    case SensorProperty::heading: return 0;
    case SensorProperty::rotation: return 1;
    case SensorProperty::acceleration: return 2;
    case SensorProperty::position: return 3;
    case SensorProperty::velocity: return 4;
    case SensorProperty::hue: return 5;
    case SensorProperty::proximity: return 6;
    case SensorProperty::distance: return 7;
    case SensorProperty::x: return 8;
    case SensorProperty::y: return 9;
    case SensorProperty::object_count: return 10;
    case SensorProperty::object_x: return 11;
    case SensorProperty::object_y: return 12;
  }
  return kPropertySlots;
}

uint8_t Simulation::motorIndex(int8_t signedPort) {
  return static_cast<uint8_t>(signedPort < 0 ? -signedPort - 1 :
                                               signedPort - 1);
}

uint8_t Simulation::smartIndex(int8_t port) {
  return static_cast<uint8_t>(port - 1);
}

uint8_t Simulation::threeWireIndex(char port) {
  return static_cast<uint8_t>(port - 'A');
}

Status diagnoseMotorIO(const MotorIO* io, int8_t signedPort,
                       DiagnosticReport* report) {
  clearReport(report);
  if (report == 0) {
    return Status::invalid_argument;
  }
  if (signedPort == 0 || signedPort < -21 || signedPort > 21) {
    return Status::invalid_argument;
  }
  if (io == 0) {
    addDiagnostic(report, DiagnosticKind::motor_read_position,
                  DiagnosticSeverity::missing, Status::not_configured,
                  signedPort);
    addDiagnostic(report, DiagnosticKind::motor_write_voltage,
                  DiagnosticSeverity::missing, Status::not_configured,
                  signedPort);
    addDiagnostic(report, DiagnosticKind::motor_configure,
                  DiagnosticSeverity::unsupported, Status::unsupported,
                  signedPort);
    return Status::ok;
  }
  if (io->readPosition == 0) {
    addDiagnostic(report, DiagnosticKind::motor_read_position,
                  DiagnosticSeverity::missing, Status::not_configured,
                  signedPort);
  } else {
    float value = 0.0f;
    const Status status =
        io->readPosition(io->context, signedPort, &value);
    addDiagnostic(report, DiagnosticKind::motor_read_position,
                  status == Status::ok ? DiagnosticSeverity::healthy :
                                        DiagnosticSeverity::failing,
                  status, signedPort);
  }
  if (io->writeVoltage == 0) {
    addDiagnostic(report, DiagnosticKind::motor_write_voltage,
                  DiagnosticSeverity::missing, Status::not_configured,
                  signedPort);
  } else {
    addDiagnostic(report, DiagnosticKind::motor_write_voltage,
                  DiagnosticSeverity::healthy, Status::ok, signedPort);
  }
  if (io->configure == 0) {
    addDiagnostic(report, DiagnosticKind::motor_configure,
                  DiagnosticSeverity::unsupported, Status::unsupported,
                  signedPort);
  } else {
    addDiagnostic(report, DiagnosticKind::motor_configure,
                  DiagnosticSeverity::healthy, Status::ok, signedPort);
  }
  return Status::ok;
}

Status diagnoseSensorIO(const SensorIO* io, int8_t port,
                        DiagnosticReport* report) {
  clearReport(report);
  if (report == 0) {
    return Status::invalid_argument;
  }
  if (port < 1 || port > 21) {
    return Status::invalid_argument;
  }
  if (io == 0) {
    addDiagnostic(report, DiagnosticKind::sensor_read,
                  DiagnosticSeverity::missing, Status::not_configured, port);
    addDiagnostic(report, DiagnosticKind::sensor_calibrate,
                  DiagnosticSeverity::unsupported, Status::unsupported, port);
    return Status::ok;
  }
  if (io->read == 0) {
    addDiagnostic(report, DiagnosticKind::sensor_read,
                  DiagnosticSeverity::missing, Status::not_configured, port);
  } else {
    addDiagnostic(report, DiagnosticKind::sensor_read,
                  DiagnosticSeverity::healthy, Status::ok, port);
  }
  if (io->calibrate == 0) {
    addDiagnostic(report, DiagnosticKind::sensor_calibrate,
                  DiagnosticSeverity::unsupported, Status::unsupported, port);
  } else {
    addDiagnostic(report, DiagnosticKind::sensor_calibrate,
                  DiagnosticSeverity::healthy, Status::ok, port);
  }
  return Status::ok;
}

Status diagnoseSensorIO(const SensorIO* io, int8_t port,
                        SensorKind kind, SensorProperty property,
                        DiagnosticReport* report) {
  clearReport(report);
  if (report == 0) {
    return Status::invalid_argument;
  }
  if (port < 1 || port > 21) {
    return Status::invalid_argument;
  }
  if (io == 0) {
    addDiagnostic(report, DiagnosticKind::sensor_read,
                  DiagnosticSeverity::missing, Status::not_configured, port);
    addDiagnostic(report, DiagnosticKind::sensor_calibrate,
                  DiagnosticSeverity::unsupported, Status::unsupported, port);
    return Status::ok;
  }
  if (io->read == 0) {
    addDiagnostic(report, DiagnosticKind::sensor_read,
                  DiagnosticSeverity::missing, Status::not_configured, port);
  } else {
    float value = 0.0f;
    const Status status =
        io->read(io->context, port, kind, property, 0, &value);
    addDiagnostic(report, DiagnosticKind::sensor_read,
                  status == Status::ok ? DiagnosticSeverity::healthy :
                                        DiagnosticSeverity::failing,
                  status, port);
  }
  if (io->calibrate == 0) {
    addDiagnostic(report, DiagnosticKind::sensor_calibrate,
                  DiagnosticSeverity::unsupported, Status::unsupported, port);
  } else {
    addDiagnostic(report, DiagnosticKind::sensor_calibrate,
                  DiagnosticSeverity::healthy, Status::ok, port);
  }
  return Status::ok;
}

Status diagnoseThreeWireIO(const ThreeWireIO* io,
                           DiagnosticReport* report) {
  clearReport(report);
  if (report == 0) {
    return Status::invalid_argument;
  }
  if (io == 0) {
    addDiagnostic(report, DiagnosticKind::three_wire_read_digital,
                  DiagnosticSeverity::missing, Status::not_configured);
    addDiagnostic(report, DiagnosticKind::three_wire_write_digital,
                  DiagnosticSeverity::missing, Status::not_configured);
    addDiagnostic(report, DiagnosticKind::three_wire_read_analog,
                  DiagnosticSeverity::missing, Status::not_configured);
    addDiagnostic(report, DiagnosticKind::three_wire_read_encoder,
                  DiagnosticSeverity::missing, Status::not_configured);
    return Status::ok;
  }
  if (io->readDigital == 0) {
    addDiagnostic(report, DiagnosticKind::three_wire_read_digital,
                  DiagnosticSeverity::missing, Status::not_configured);
  } else {
    bool value = false;
    const Status status =
        io->readDigital(io->context, 'A', &value);
    addDiagnostic(report, DiagnosticKind::three_wire_read_digital,
                  status == Status::ok ? DiagnosticSeverity::healthy :
                                        DiagnosticSeverity::failing,
                  status, 0, 'A');
  }
  if (io->writeDigital == 0) {
    addDiagnostic(report, DiagnosticKind::three_wire_write_digital,
                  DiagnosticSeverity::missing, Status::not_configured);
  } else {
    addDiagnostic(report, DiagnosticKind::three_wire_write_digital,
                  DiagnosticSeverity::healthy, Status::ok);
  }
  if (io->readAnalog == 0) {
    addDiagnostic(report, DiagnosticKind::three_wire_read_analog,
                  DiagnosticSeverity::missing, Status::not_configured);
  } else {
    int32_t value = 0;
    const Status status =
        io->readAnalog(io->context, 'A', &value);
    addDiagnostic(report, DiagnosticKind::three_wire_read_analog,
                  status == Status::ok ? DiagnosticSeverity::healthy :
                                        DiagnosticSeverity::failing,
                  status, 0, 'A');
  }
  if (io->readEncoder == 0) {
    addDiagnostic(report, DiagnosticKind::three_wire_read_encoder,
                  DiagnosticSeverity::missing, Status::not_configured);
  } else {
    int32_t value = 0;
    const Status status =
        io->readEncoder(io->context, 'A', 'B', &value);
    addDiagnostic(report, DiagnosticKind::three_wire_read_encoder,
                  status == Status::ok ? DiagnosticSeverity::healthy :
                                        DiagnosticSeverity::failing,
                  status, 0, 'A');
  }
  return Status::ok;
}

Status diagnoseIO(const MotorIO* motor,
                  const SensorIO* sensor,
                  const ThreeWireIO* threeWire,
                  DiagnosticReport* report) {
  if (report == 0) {
    return Status::invalid_argument;
  }
  clearReport(report);
  DiagnosticReport part;

  diagnoseMotorIO(motor, 1, &part);
  for (uint8_t i = 0; i < part.count &&
                     report->count < DiagnosticReport::kCapacity; ++i) {
    report->entries[report->count++] = part.entries[i];
  }

  diagnoseSensorIO(sensor, 1, &part);
  for (uint8_t i = 0; i < part.count &&
                     report->count < DiagnosticReport::kCapacity; ++i) {
    report->entries[report->count++] = part.entries[i];
  }

  diagnoseThreeWireIO(threeWire, &part);
  for (uint8_t i = 0; i < part.count &&
                     report->count < DiagnosticReport::kCapacity; ++i) {
    report->entries[report->count++] = part.entries[i];
  }
  return report->count < DiagnosticReport::kCapacity ? Status::ok :
                                                       Status::capacity_exceeded;
}

}
}
