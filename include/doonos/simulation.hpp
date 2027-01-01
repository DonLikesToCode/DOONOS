#pragma once

#include "doonos/config.hpp"
#include "doonos/motor.hpp"
#include "doonos/sensors.hpp"
#include "doonos/status.hpp"
#include "doonos/three_wire.hpp"

#include <stdint.h>

namespace doonos {
namespace simulation {

using hardware::MotorConfiguration;
using hardware::MotorIO;
using hardware::SensorIO;
using hardware::SensorKind;
using hardware::SensorProperty;
using hardware::ThreeWireIO;

enum class DiagnosticSeverity : uint8_t {
  healthy,
  missing,
  failing,
  unsupported
};

enum class DiagnosticKind : uint8_t {
  motor_read_position,
  motor_write_voltage,
  motor_configure,
  sensor_read,
  sensor_calibrate,
  three_wire_read_digital,
  three_wire_write_digital,
  three_wire_read_analog,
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
  static const uint8_t kCapacity = config::kDiagnosticCapacity;

  DiagnosticEntry entries[kCapacity];
  uint8_t count;

  bool ok() const;
  bool safeForHardwareReadOnly() const;
};

class Simulation {
 public:
  static const uint8_t kMaxMotorPorts = config::kMotorPortCount;
  static const uint8_t kMaxSmartPorts = config::kSmartPortCount;
  static const uint8_t kMaxThreeWirePorts = config::kThreeWirePortCount;
  static const uint8_t kPropertySlots = config::kSensorPropertySlots;
  static const uint8_t kVisionSlots = config::kVisionSlots;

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

 private:
  float motorPositions_[kMaxMotorPorts];
  float motorVoltages_[kMaxMotorPorts];
  MotorConfiguration motorConfigurations_[kMaxMotorPorts];
  bool motorConfigured_[kMaxMotorPorts];
  float sensorValues_[kMaxSmartPorts * kPropertySlots];
  float visionX_[kMaxSmartPorts * kVisionSlots];
  float visionY_[kMaxSmartPorts * kVisionSlots];
  bool digitalValues_[kMaxThreeWirePorts];
  int32_t analogValues_[kMaxThreeWirePorts];
  int32_t encoderValues_[kMaxThreeWirePorts * kMaxThreeWirePorts];

  static Status motorReadPosition(void* context, int8_t signedPort,
                                  float* degrees);
  static Status motorWriteVoltage(void* context, int8_t signedPort,
                                  float millivolts);
  static Status motorConfigure(void* context, int8_t signedPort,
                               const MotorConfiguration* configuration);

  static Status sensorRead(void* context, int8_t port, SensorKind kind,
                           SensorProperty property, uint8_t objectIndex,
                           float* value);
  static Status sensorCalibrate(void* context, int8_t port,
                                SensorKind kind);

  static Status threeWireReadDigital(void* context, char port, bool* value);
  static Status threeWireWriteDigital(void* context, char port, bool value);
  static Status threeWireReadAnalog(void* context, char port,
                                    int32_t* value);
  static Status threeWireReadEncoder(void* context, char portA, char portB,
                                     int32_t* counts);

  static bool validMotorPort(int8_t signedPort);
  static bool validSmartPort(int8_t port);
  static bool validThreeWirePort(char port);
  static bool validProperty(SensorProperty property);
  static uint8_t propertyIndex(SensorProperty property);
  static uint8_t motorIndex(int8_t signedPort);
  static uint8_t smartIndex(int8_t port);
  static uint8_t threeWireIndex(char port);
};

Status diagnoseMotorIO(const MotorIO* io, int8_t signedPort,
                       DiagnosticReport* report);
Status diagnoseSensorIO(const SensorIO* io, int8_t port,
                        DiagnosticReport* report);
Status diagnoseSensorIO(const SensorIO* io, int8_t port,
                        SensorKind kind, SensorProperty property,
                        DiagnosticReport* report);
Status diagnoseThreeWireIO(const ThreeWireIO* io,
                           DiagnosticReport* report);
Status diagnoseIO(const MotorIO* motor,
                  const SensorIO* sensor,
                  const ThreeWireIO* threeWire,
                  DiagnosticReport* report);

}
}
