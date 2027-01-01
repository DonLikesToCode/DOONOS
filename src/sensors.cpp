#include "doonos/sensors.hpp"

#include "doonos/detail/helpers.hpp"

namespace doonos {
namespace hardware {
namespace {

const SensorIO* sensorIO = 0;
const ControllerIO* controllerIO = 0;
const RadioLinkIO* radioLinkIO = 0;

}

Status installSensorIO(const SensorIO* io) {
  if (io == 0 || io->read == 0) {
    return Status::invalid_argument;
  }
  sensorIO = io;
  return Status::ok;
}

SmartSensor::SmartSensor(int8_t port, SensorKind kind,
                         SensorProperty primaryProperty)
    : port_(port),
      kind_(kind),
      primaryProperty_(primaryProperty),
      offset_(0.0f),
      filterAlpha_(0.0f),
      filteredValue_(0.0f),
      continuousMinimum_(0.0f),
      continuousMaximum_(0.0f),
      inverted_(false),
      continuous_(false),
      hasFilteredValue_(false),
      registrationStatus_(Status::ok) {
  if (!detail::validSmartPort(port_)) {
    registrationStatus_ = Status::invalid_argument;
  } else {
    registrationStatus_ = scheduler().registerTask(this);
  }
}

SmartSensor::~SmartSensor() {
  scheduler().unregisterTask(this);
}

Status SmartSensor::read(SensorProperty property, float* value,
                         uint8_t objectIndex) {
  if (value == 0) {
    return Status::invalid_argument;
  }
  if (registrationStatus_ != Status::ok) {
    return registrationStatus_;
  }
  if (property == primaryProperty_ && filterAlpha_ > 0.0f &&
      hasFilteredValue_) {
    *value = filteredValue_;
    return Status::ok;
  }
  float raw = 0.0f;
  const Status status = readRaw(property, objectIndex, &raw);
  if (status != Status::ok) {
    return status;
  }
  const float transformed =
      property == primaryProperty_ ? transform(raw) : raw;
  if (!detail::isFinite(transformed)) {
    return Status::device_error;
  }
  *value = transformed;
  return Status::ok;
}

Status SmartSensor::zero() {
  if (registrationStatus_ != Status::ok) {
    return registrationStatus_;
  }
  float raw = 0.0f;
  const Status status = readRaw(primaryProperty_, 0, &raw);
  if (status != Status::ok) {
    return status;
  }
  offset_ = -raw;
  hasFilteredValue_ = false;
  return Status::ok;
}

Status SmartSensor::setOffset(float offset) {
  if (!detail::isFinite(offset)) {
    return Status::invalid_argument;
  }
  offset_ = offset;
  hasFilteredValue_ = false;
  return Status::ok;
}

Status SmartSensor::setInverted(bool inverted) {
  inverted_ = inverted;
  hasFilteredValue_ = false;
  return Status::ok;
}

Status SmartSensor::setContinuousInput(float minimum, float maximum) {
  if (!detail::validRange(minimum, maximum)) {
    return Status::invalid_argument;
  }
  continuousMinimum_ = minimum;
  continuousMaximum_ = maximum;
  continuous_ = true;
  hasFilteredValue_ = false;
  return Status::ok;
}

Status SmartSensor::disableContinuousInput() {
  continuous_ = false;
  hasFilteredValue_ = false;
  return Status::ok;
}

Status SmartSensor::setFilterAlpha(float alpha) {
  if (!detail::isFinite(alpha) || alpha < 0.0f || alpha > 1.0f) {
    return Status::invalid_argument;
  }
  filterAlpha_ = alpha;
  hasFilteredValue_ = false;
  return Status::ok;
}

Status SmartSensor::calibrate() {
  if (registrationStatus_ != Status::ok) {
    return registrationStatus_;
  }
  if (sensorIO == 0) {
    return Status::not_configured;
  }
  if (sensorIO->calibrate == 0) {
    return Status::unsupported;
  }
  return sensorIO->calibrate(sensorIO->context, port_, kind_);
}

Status SmartSensor::periodicUpdate(float dt) {
  if (!detail::isFinite(dt) || dt <= 0.0f) {
    return Status::invalid_argument;
  }
  if (registrationStatus_ != Status::ok) {
    return registrationStatus_;
  }
  if (filterAlpha_ == 0.0f) {
    return Status::ok;
  }
  float raw = 0.0f;
  const Status status = readRaw(primaryProperty_, 0, &raw);
  if (status != Status::ok) {
    return status;
  }
  const float transformed = transform(raw);
  if (!detail::isFinite(transformed)) {
    return Status::device_error;
  }
  if (!hasFilteredValue_) {
    filteredValue_ = transformed;
    hasFilteredValue_ = true;
  } else {
    float filtered = 0.0f;
    const Status filterStatus =
        filterValue(filteredValue_, transformed, filterAlpha_, &filtered);
    if (filterStatus != Status::ok) {
      return filterStatus;
    }
    if (!detail::isFinite(filtered)) {
      return Status::device_error;
    }
    filteredValue_ = filtered;
  }
  return Status::ok;
}

int8_t SmartSensor::port() const {
  return port_;
}

Status SmartSensor::readPrimary(float* value) {
  return read(primaryProperty_, value);
}

Status SmartSensor::readRaw(SensorProperty property, uint8_t objectIndex,
                            float* value) const {
  if (sensorIO == 0) {
    return Status::not_configured;
  }
  const Status status = sensorIO->read(sensorIO->context, port_, kind_,
                                       property, objectIndex, value);
  if (status != Status::ok) {
    return status;
  }
  return detail::isFinite(*value) ? Status::ok : Status::device_error;
}

float SmartSensor::transform(float value) const {
  value += offset_;
  if (inverted_) {
    value = -value;
  }
  if (continuous_) {
    const float range = continuousMaximum_ - continuousMinimum_;
    value = detail::wrapAngle(value, continuousMinimum_, range);
  }
  return value;
}

Status SmartSensor::filterValue(float previous, float input, float alpha,
                                float* filtered) const {
  if (filtered == 0 || !detail::isFinite(previous) ||
      !detail::isFinite(input) || !detail::isFinite(alpha) || alpha < 0.0f ||
      alpha > 1.0f) {
    return Status::invalid_argument;
  }
  *filtered = previous + alpha * (input - previous);
  return Status::ok;
}

InertialSensor::InertialSensor(int8_t port)
    : SmartSensor(port, SensorKind::inertial, SensorProperty::heading) {}

Status InertialSensor::heading(float* degrees) {
  return read(SensorProperty::heading, degrees);
}

Status InertialSensor::rotation(float* degrees) {
  return read(SensorProperty::rotation, degrees);
}

Status InertialSensor::acceleration(float* value) {
  return read(SensorProperty::acceleration, value);
}

RotationSensor::RotationSensor(int8_t port)
    : SmartSensor(port, SensorKind::rotation, SensorProperty::position) {}

Status RotationSensor::position(float* degrees) {
  return read(SensorProperty::position, degrees);
}

Status RotationSensor::velocity(float* degreesPerSecond) {
  return read(SensorProperty::velocity, degreesPerSecond);
}

OpticalSensor::OpticalSensor(int8_t port)
    : SmartSensor(port, SensorKind::optical, SensorProperty::hue) {}

Status OpticalSensor::hue(float* degrees) {
  return read(SensorProperty::hue, degrees);
}

Status OpticalSensor::proximity(float* percent) {
  return read(SensorProperty::proximity, percent);
}

DistanceSensor::DistanceSensor(int8_t port)
    : SmartSensor(port, SensorKind::distance, SensorProperty::distance) {}

Status DistanceSensor::millimeters(float* value) {
  return read(SensorProperty::distance, value);
}

GPSSensor::GPSSensor(int8_t port)
    : SmartSensor(port, SensorKind::gps, SensorProperty::heading) {}

Status GPSSensor::x(float* millimeters) {
  return read(SensorProperty::x, millimeters);
}

Status GPSSensor::y(float* millimeters) {
  return read(SensorProperty::y, millimeters);
}

Status GPSSensor::heading(float* degrees) {
  return read(SensorProperty::heading, degrees);
}

VisionSensor::VisionSensor(int8_t port)
    : SmartSensor(port, SensorKind::vision, SensorProperty::object_count) {}

Status VisionSensor::objectCount(float* count) {
  return read(SensorProperty::object_count, count);
}

Status VisionSensor::objectX(uint8_t index, float* center) {
  return read(SensorProperty::object_x, center, index);
}

Status VisionSensor::objectY(uint8_t index, float* center) {
  return read(SensorProperty::object_y, center, index);
}

Status installControllerIO(const ControllerIO* io) {
  if (io == 0 || io->readAxis == 0 || io->readButton == 0) {
    return Status::invalid_argument;
  }
  controllerIO = io;
  return Status::ok;
}

ControllerButton::ControllerButton(Controller* controller,
                                   ControllerButtonId id)
    : controller_(controller), id_(id) {}

Status ControllerButton::pressed(bool* value) const {
  if (controller_ == 0 || value == 0) {
    return Status::invalid_argument;
  }
  if (controllerIO == 0) {
    return Status::not_configured;
  }
  return controllerIO->readButton(controllerIO->context, controller_->id(),
                                  id_, value);
}

BooleanInput ControllerButton::input() {
  return BooleanInput{this, readInput};
}

Status ControllerButton::readInput(void* context, bool* value) {
  if (context == 0) {
    return Status::invalid_argument;
  }
  return static_cast<ControllerButton*>(context)->pressed(value);
}

Controller::Controller(uint8_t id)
    : a(this, ControllerButtonId::a),
      b(this, ControllerButtonId::b),
      x(this, ControllerButtonId::x),
      y(this, ControllerButtonId::y),
      l1(this, ControllerButtonId::l1),
      l2(this, ControllerButtonId::l2),
      r1(this, ControllerButtonId::r1),
      r2(this, ControllerButtonId::r2),
      up(this, ControllerButtonId::up),
      down(this, ControllerButtonId::down),
      left(this, ControllerButtonId::left),
      right(this, ControllerButtonId::right),
      id_(id) {}

Status Controller::axis(ControllerAxis axis, float* value) const {
  if (!detail::validController(id_) || value == 0) {
    return Status::invalid_argument;
  }
  if (controllerIO == 0) {
    return Status::not_configured;
  }
  return controllerIO->readAxis(controllerIO->context, id_, axis, value);
}

Status Controller::rumble(const char* pattern) const {
  if (!detail::validController(id_) || pattern == 0) {
    return Status::invalid_argument;
  }
  if (controllerIO == 0 || controllerIO->rumble == 0) {
    return Status::not_configured;
  }
  return controllerIO->rumble(controllerIO->context, id_, pattern);
}

Status Controller::connected(bool* value) const {
  if (!detail::validController(id_) || value == 0) {
    return Status::invalid_argument;
  }
  if (controllerIO == 0 || controllerIO->connected == 0) {
    return Status::not_configured;
  }
  return controllerIO->connected(controllerIO->context, id_, value);
}

uint8_t Controller::id() const {
  return id_;
}

Status installRadioLinkIO(const RadioLinkIO* io) {
  if (io == 0 || io->connected == 0) {
    return Status::invalid_argument;
  }
  radioLinkIO = io;
  return Status::ok;
}

Status RadioLink::connected(bool* value) const {
  if (value == 0) {
    return Status::invalid_argument;
  }
  if (radioLinkIO == 0) {
    return Status::not_configured;
  }
  return radioLinkIO->connected(radioLinkIO->context, value);
}

}
}
