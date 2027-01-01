#include "doonos/three_wire.hpp"

#include "doonos/detail/helpers.hpp"

namespace doonos {
namespace hardware {
namespace {

const ThreeWireIO* threeWireIO = 0;

}

Status installThreeWireIO(const ThreeWireIO* io) {
  if (io == 0) {
    return Status::invalid_argument;
  }
  threeWireIO = io;
  return Status::ok;
}

DigitalInput::DigitalInput(char port) : port_(port) {}

Status DigitalInput::read(bool* value) const {
  if (!detail::validThreeWirePort(port_) || value == 0) {
    return Status::invalid_argument;
  }
  if (threeWireIO == 0 || threeWireIO->readDigital == 0) {
    return Status::not_configured;
  }
  return threeWireIO->readDigital(threeWireIO->context, port_, value);
}

DigitalOutput::DigitalOutput(char port) : port_(port), value_(false) {}

Status DigitalOutput::set(bool value) {
  if (!detail::validThreeWirePort(port_)) {
    return Status::invalid_argument;
  }
  if (threeWireIO == 0 || threeWireIO->writeDigital == 0) {
    return Status::not_configured;
  }
  const Status status =
      threeWireIO->writeDigital(threeWireIO->context, port_, value);
  if (status == Status::ok) {
    value_ = value;
  }
  return status;
}

bool DigitalOutput::value() const {
  return value_;
}

AnalogInput::AnalogInput(char port) : port_(port) {}

Status AnalogInput::read(int32_t* value) const {
  if (!detail::validThreeWirePort(port_) || value == 0) {
    return Status::invalid_argument;
  }
  if (threeWireIO == 0 || threeWireIO->readAnalog == 0) {
    return Status::not_configured;
  }
  return threeWireIO->readAnalog(threeWireIO->context, port_, value);
}

LimitSwitch::LimitSwitch(char port, bool normallyClosed)
    : input_(port), normallyClosed_(normallyClosed) {}

Status LimitSwitch::pressed(bool* value) const {
  if (value == 0) {
    return Status::invalid_argument;
  }
  bool raw = false;
  const Status status = input_.read(&raw);
  if (status == Status::ok) {
    *value = normallyClosed_ ? !raw : raw;
  }
  return status;
}

QuadratureEncoder::QuadratureEncoder(char portA, char portB)
    : portA_(portA), portB_(portB) {}

Status QuadratureEncoder::counts(int32_t* value) const {
  if (!detail::validThreeWirePort(portA_) ||
      !detail::validThreeWirePort(portB_) || portA_ == portB_ ||
      value == 0) {
    return Status::invalid_argument;
  }
  if (threeWireIO == 0 || threeWireIO->readEncoder == 0) {
    return Status::not_configured;
  }
  return threeWireIO->readEncoder(threeWireIO->context, portA_, portB_, value);
}

Solenoid::Solenoid(char port, float debounceSeconds)
    : port_(port),
      extended_(false),
      stateKnown_(false),
      previousButton_(false),
      buttonBound_(false),
      button_{0, 0},
      debouncer_(debounceSeconds),
      registrationStatus_(scheduler().registerTask(this)) {}

Solenoid::~Solenoid() {
  scheduler().unregisterTask(this);
}

Status Solenoid::set(bool extended) {
  if (!detail::validThreeWirePort(port_)) {
    return Status::invalid_argument;
  }
  if (threeWireIO == 0 || threeWireIO->writeDigital == 0) {
    return Status::not_configured;
  }
  const Status status =
      threeWireIO->writeDigital(threeWireIO->context, port_, extended);
  if (status == Status::ok) {
    extended_ = extended;
    stateKnown_ = true;
  }
  return status;
}

Status Solenoid::toggle() {
  return set(!extended_);
}

Status Solenoid::bindToggle(const BooleanInput& input) {
  if (input.read == 0) {
    return Status::invalid_argument;
  }
  button_ = input;
  buttonBound_ = true;
  previousButton_ = false;
  debouncer_.reset(false);
  return registrationStatus_;
}

Status Solenoid::extended(bool* value) const {
  if (value == 0) {
    return Status::invalid_argument;
  }
  if (!stateKnown_) {
    return Status::not_configured;
  }
  *value = extended_;
  return Status::ok;
}

Status Solenoid::periodicUpdate(float dt) {
  if (registrationStatus_ != Status::ok) {
    return registrationStatus_;
  }
  if (!detail::validThreeWirePort(port_)) {
    return Status::invalid_argument;
  }
  if (!buttonBound_) {
    return Status::ok;
  }
  bool raw = false;
  const Status readStatus = button_.read(button_.context, &raw);
  if (readStatus != Status::ok) {
    return readStatus;
  }
  bool filtered = false;
  const Status debounceStatus = debouncer_.calculate(raw, dt, &filtered);
  if (debounceStatus != Status::ok) {
    return debounceStatus;
  }
  if (filtered && !previousButton_) {
    const Status toggleStatus = toggle();
    if (toggleStatus != Status::ok) {
      return toggleStatus;
    }
  }
  previousButton_ = filtered;
  return Status::ok;
}

}
}
