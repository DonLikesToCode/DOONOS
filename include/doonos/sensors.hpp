#pragma once

#include "doonos/config.hpp"
#include "doonos/hal/sensor.hpp"
#include "doonos/input.hpp"
#include "doonos/runtime.hpp"

#include <stdint.h>

namespace doonos {
namespace hardware {

using SensorKind = hal::SensorKind;
using SensorProperty = hal::SensorProperty;
using SensorIO = hal::SensorIO;

Status installSensorIO(const SensorIO* io);

class SmartSensor : public PeriodicTask {
 public:
  SmartSensor(int8_t port, SensorKind kind, SensorProperty primaryProperty);
  ~SmartSensor() override;

  Status read(SensorProperty property, float* value,
              uint8_t objectIndex = 0);
  Status zero();
  Status setOffset(float offset);
  Status setInverted(bool inverted);
  Status setContinuousInput(float minimum, float maximum);
  Status disableContinuousInput();
  Status setFilterAlpha(float alpha);
  Status calibrate();
  Status periodicUpdate(float dt) override;

 protected:
  int8_t port() const;
  Status readPrimary(float* value);
  virtual Status filterValue(float previous, float input, float alpha,
                             float* filtered) const;

 private:
  Status readRaw(SensorProperty property, uint8_t objectIndex,
                 float* value) const;
  float transform(float value) const;

  int8_t port_;
  SensorKind kind_;
  SensorProperty primaryProperty_;
  float offset_;
  float filterAlpha_;
  float filteredValue_;
  float continuousMinimum_;
  float continuousMaximum_;
  bool inverted_;
  bool continuous_;
  bool hasFilteredValue_;
  Status registrationStatus_;
};

class InertialSensor : public SmartSensor {
 public:
  explicit InertialSensor(int8_t port);
  Status heading(float* degrees);
  Status rotation(float* degrees);
  Status acceleration(float* value);
};

class RotationSensor : public SmartSensor {
 public:
  explicit RotationSensor(int8_t port);
  Status position(float* degrees);
  Status velocity(float* degreesPerSecond);
};

class OpticalSensor : public SmartSensor {
 public:
  explicit OpticalSensor(int8_t port);
  Status hue(float* degrees);
  Status proximity(float* percent);
};

class DistanceSensor : public SmartSensor {
 public:
  explicit DistanceSensor(int8_t port);
  Status millimeters(float* value);
};

class GPSSensor : public SmartSensor {
 public:
  explicit GPSSensor(int8_t port);
  Status x(float* millimeters);
  Status y(float* millimeters);
  Status heading(float* degrees);
};

class VisionSensor : public SmartSensor {
 public:
  explicit VisionSensor(int8_t port);
  Status objectCount(float* count);
  Status objectX(uint8_t index, float* center);
  Status objectY(uint8_t index, float* center);
};

using ControllerAxis = hal::ControllerAxis;
using ControllerButtonId = hal::ControllerButtonId;
using ControllerIO = hal::ControllerIO;

Status installControllerIO(const ControllerIO* io);

class Controller;

class ControllerButton {
 public:
  ControllerButton(Controller* controller, ControllerButtonId id);
  Status pressed(bool* value) const;
  BooleanInput input();

 private:
  static Status readInput(void* context, bool* value);

  Controller* controller_;
  ControllerButtonId id_;
};

class Controller {
 public:
  explicit Controller(uint8_t id);
  Controller(const Controller&) = delete;
  Controller& operator=(const Controller&) = delete;

  Status axis(ControllerAxis axis, float* value) const;
  Status rumble(const char* pattern) const;
  Status connected(bool* value) const;
  uint8_t id() const;

  ControllerButton a;
  ControllerButton b;
  ControllerButton x;
  ControllerButton y;
  ControllerButton l1;
  ControllerButton l2;
  ControllerButton r1;
  ControllerButton r2;
  ControllerButton up;
  ControllerButton down;
  ControllerButton left;
  ControllerButton right;

 private:
  friend class ControllerButton;

  uint8_t id_;
};

using RadioLinkIO = hal::RadioLinkIO;

Status installRadioLinkIO(const RadioLinkIO* io);

class RadioLink {
 public:
  Status connected(bool* value) const;
};

}
}
