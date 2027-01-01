#include "doonos/motor.hpp"

namespace doonos {
namespace hardware {
namespace {

const float kMaximumVoltageMillivolts = 12000.0f;
const MotorIO* motorIO = 0;

bool finite(float value) {
  return __builtin_isfinite(value);
}

float absolute(float value) {
  return __builtin_fabsf(value);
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

bool validPort(int8_t signedPort) {
  return signedPort != 0 && signedPort >= -21 && signedPort <= 21;
}

}

Status installMotorIO(const MotorIO* io) {
  if (io == 0 || io->writeVoltage == 0 || io->readPosition == 0) {
    return Status::invalid_argument;
  }
  motorIO = io;
  return Status::ok;
}

Motor::Motor(int8_t signedPort, Gearset gearset, MotorType type)
    : signedPort_(signedPort),
      configuration_{gearset, type, BrakeMode::coast, 0.0f, 0.0f},
      leader_(0),
      followMode_(FollowMode::output),
      commandedVoltage_(0.0f),
      appliedVoltage_(0.0f),
      deadbandMillivolts_(0.0f),
      slewRate_(0.0f),
      invertFollower_(false),
      configurationDirty_(true),
      registrationStatus_(Status::ok) {
  if (!validPort(signedPort_)) {
    registrationStatus_ = Status::invalid_argument;
    return;
  }
  registrationStatus_ = scheduler().registerTask(this);
}

Motor::~Motor() {
  scheduler().unregisterTask(this);
}

Status Motor::setVoltage(float millivolts) {
  if (!finite(millivolts)) {
    return Status::invalid_argument;
  }
  if (leader_ != 0) {
    return Status::unsupported;
  }
  commandedVoltage_ =
      clamp(millivolts, -kMaximumVoltageMillivolts,
            kMaximumVoltageMillivolts);
  return registrationStatus_;
}

Status Motor::setBrakeMode(BrakeMode mode) {
  if (mode != BrakeMode::coast && mode != BrakeMode::brake &&
      mode != BrakeMode::hold) {
    return Status::invalid_argument;
  }
  configuration_.brakeMode = mode;
  configurationDirty_ = true;
  return registrationStatus_;
}

Status Motor::setCurrentLimit(float milliamps) {
  if (!finite(milliamps) || milliamps < 0.0f) {
    return Status::invalid_argument;
  }
  configuration_.currentLimitMilliamps = milliamps;
  configurationDirty_ = true;
  return registrationStatus_;
}

Status Motor::setVoltageCompensation(float millivolts) {
  if (!finite(millivolts) || millivolts < 0.0f ||
      millivolts > kMaximumVoltageMillivolts) {
    return Status::invalid_argument;
  }
  configuration_.voltageCompensationMillivolts = millivolts;
  configurationDirty_ = true;
  return registrationStatus_;
}

Status Motor::setDeadband(float millivolts) {
  if (!finite(millivolts) || millivolts < 0.0f) {
    return Status::invalid_argument;
  }
  deadbandMillivolts_ = millivolts;
  return Status::ok;
}

Status Motor::setSlewRate(float millivoltsPerSecond) {
  if (!finite(millivoltsPerSecond) || millivoltsPerSecond < 0.0f) {
    return Status::invalid_argument;
  }
  slewRate_ = millivoltsPerSecond;
  return Status::ok;
}

Status Motor::follow(Motor& leader, bool invert, FollowMode mode) {
  if (&leader == this) {
    return Status::invalid_argument;
  }
  Motor* current = &leader;
  for (uint8_t i = 0; current != 0 && i < Scheduler::kCapacity; ++i) {
    if (current == this) {
      return Status::invalid_argument;
    }
    current = current->leader_;
  }
  if (current != 0) {
    return Status::capacity_exceeded;
  }
  if (mode == FollowMode::setpoint) {
    float ignored = 0.0f;
    if (!leader.followerSetpoint(&ignored) ||
        setFollowerSetpoint(ignored) == Status::unsupported) {
      return Status::unsupported;
    }
  }
  leader_ = &leader;
  invertFollower_ = invert;
  followMode_ = mode;
  return Status::ok;
}

Status Motor::stop() {
  return setVoltage(0.0f);
}

Status Motor::position(float* degrees) {
  if (degrees == 0) {
    return Status::invalid_argument;
  }
  if (motorIO == 0) {
    return Status::not_configured;
  }
  return motorIO->readPosition(motorIO->context, signedPort_, degrees);
}

float Motor::commandedVoltage() const {
  return commandedVoltage_;
}

int8_t Motor::signedPort() const {
  return signedPort_;
}

Status Motor::periodicUpdate(float dt) {
  if (!finite(dt) || dt <= 0.0f) {
    return Status::invalid_argument;
  }
  float requested = commandedVoltage_;
  bool handled = false;
  const Status followerStatus = updateFollower(&requested, &handled);
  if (followerStatus != Status::ok) {
    return followerStatus;
  }
  if (handled && followMode_ == FollowMode::setpoint) {
    return Status::unsupported;
  }
  if (handled) {
    commandedVoltage_ = requested;
  }
  return applyVoltage(commandedVoltage_, dt);
}

Status Motor::setFollowerSetpoint(float setpoint) {
  (void)setpoint;
  return Status::unsupported;
}

bool Motor::followerSetpoint(float* setpoint) const {
  (void)setpoint;
  return false;
}

Status Motor::applyVoltage(float millivolts, float dt) {
  if (motorIO == 0) {
    return Status::not_configured;
  }
  if (configurationDirty_) {
    if (motorIO->configure == 0) {
      return Status::unsupported;
    }
    const Status configStatus =
        motorIO->configure(motorIO->context, signedPort_, &configuration_);
    if (configStatus != Status::ok) {
      return configStatus;
    }
    configurationDirty_ = false;
  }
  if (absolute(millivolts) < deadbandMillivolts_) {
    millivolts = 0.0f;
  }
  if (slewRate_ > 0.0f) {
    const float maximumDelta = slewRate_ * dt;
    millivolts = clamp(millivolts, appliedVoltage_ - maximumDelta,
                       appliedVoltage_ + maximumDelta);
  }
  millivolts = clamp(millivolts, -kMaximumVoltageMillivolts,
                     kMaximumVoltageMillivolts);
  const Status status =
      motorIO->writeVoltage(motorIO->context, signedPort_, millivolts);
  if (status == Status::ok) {
    appliedVoltage_ = millivolts;
  }
  return status;
}

Status Motor::updateFollower(float* voltage, bool* handled) {
  if (voltage == 0 || handled == 0) {
    return Status::invalid_argument;
  }
  *handled = false;
  if (leader_ == 0) {
    return Status::ok;
  }
  const float direction = invertFollower_ ? -1.0f : 1.0f;
  if (followMode_ == FollowMode::output) {
    *voltage = direction * leader_->commandedVoltage_;
    *handled = true;
    return Status::ok;
  }
  float setpoint = 0.0f;
  if (!leader_->followerSetpoint(&setpoint)) {
    return Status::unsupported;
  }
  const Status status = setFollowerSetpoint(direction * setpoint);
  *handled = status == Status::ok;
  return status;
}

void Motor::setInternalVoltage(float millivolts) {
  commandedVoltage_ =
      clamp(millivolts, -kMaximumVoltageMillivolts,
            kMaximumVoltageMillivolts);
}

MotorGroup::MotorGroup()
    : motors_{}, count_(0), registrationStatus_(scheduler().registerTask(this)) {}

MotorGroup::~MotorGroup() {
  scheduler().unregisterTask(this);
}

Status MotorGroup::add(Motor& motor) {
  for (uint8_t i = 0; i < count_; ++i) {
    if (motors_[i] == &motor) {
      return Status::ok;
    }
  }
  if (count_ == kMaxMotors) {
    return Status::capacity_exceeded;
  }
  motors_[count_++] = &motor;
  return registrationStatus_;
}

Status MotorGroup::setVoltage(float millivolts) {
  Status result = registrationStatus_;
  for (uint8_t i = 0; i < count_; ++i) {
    const Status status = motors_[i]->setVoltage(millivolts);
    if (status != Status::ok && result == Status::ok) {
      result = status;
    }
  }
  return result;
}

Status MotorGroup::stop() {
  return setVoltage(0.0f);
}

uint8_t MotorGroup::size() const {
  return count_;
}

Status MotorGroup::periodicUpdate(float dt) {
  if (!finite(dt) || dt <= 0.0f) {
    return Status::invalid_argument;
  }
  return registrationStatus_;
}

ServoMotor::ServoMotor(int8_t signedPort, Gearset gearset, MotorType type,
                       const control::Gains& gains)
    : Motor(signedPort, gearset, type),
      controller_(gains),
      targetLimiter_(1.0e30f),
      requestedTarget_(0.0f),
      minimumDegrees_(0.0f),
      maximumDegrees_(0.0f),
      measuredPosition_(0.0f),
      softLimitsEnabled_(false),
      hasMeasuredPosition_(false),
      controllerStatus_(Status::ok) {}

Status ServoMotor::setTargetPosition(float degrees) {
  if (!finite(degrees)) {
    return Status::invalid_argument;
  }
  if (softLimitsEnabled_ &&
      (degrees < minimumDegrees_ || degrees > maximumDegrees_)) {
    return Status::invalid_argument;
  }
  requestedTarget_ = degrees;
  return Status::ok;
}

Status ServoMotor::setSoftLimits(float minimumDegrees, float maximumDegrees) {
  if (!finite(minimumDegrees) || !finite(maximumDegrees) ||
      minimumDegrees >= maximumDegrees) {
    return Status::invalid_argument;
  }
  minimumDegrees_ = minimumDegrees;
  maximumDegrees_ = maximumDegrees;
  softLimitsEnabled_ = true;
  requestedTarget_ = clamp(requestedTarget_, minimumDegrees_, maximumDegrees_);
  return Status::ok;
}

Status ServoMotor::setMoveRate(float degreesPerSecond) {
  return targetLimiter_.setRateLimit(degreesPerSecond);
}

Status ServoMotor::setControllerTolerance(float position, float velocity) {
  return controller_.setTolerance(position, velocity);
}

Status ServoMotor::setControllerGains(const control::Gains& gains) {
  return controller_.setGains(gains);
}

const control::Gains& ServoMotor::controllerGains() const {
  return controller_.gains();
}

Status ServoMotor::measuredPosition(float* degrees) const {
  if (degrees == 0) {
    return Status::invalid_argument;
  }
  if (!hasMeasuredPosition_) {
    return Status::not_configured;
  }
  *degrees = measuredPosition_;
  return Status::ok;
}

bool ServoMotor::atTarget() const {
  return controller_.atSetpoint();
}

float ServoMotor::targetPosition() const {
  return requestedTarget_;
}

Status ServoMotor::periodicUpdate(float dt) {
  if (!finite(dt) || dt <= 0.0f) {
    return Status::invalid_argument;
  }
  float followerVoltage = commandedVoltage();
  bool handled = false;
  const Status followerStatus = updateFollower(&followerVoltage, &handled);
  if (followerStatus != Status::ok) {
    return followerStatus;
  }
  if (handled && !followsSetpoint()) {
    return Motor::periodicUpdate(dt);
  }

  float positionDegrees = 0.0f;
  const Status readStatus = position(&positionDegrees);
  if (readStatus != Status::ok) {
    return readStatus;
  }
  measuredPosition_ = positionDegrees;
  hasMeasuredPosition_ = true;
  float target = 0.0f;
  const Status limitStatus = targetLimiter_.calculate(requestedTarget_, dt, &target);
  if (limitStatus != Status::ok) {
    return limitStatus;
  }
  float output = 0.0f;
  controllerStatus_ = controller_.calculate(target, positionDegrees, dt, 0.0f,
                                            0.0f, 1.0f, &output);
  if (controllerStatus_ != Status::ok) {
    return controllerStatus_;
  }
  setInternalVoltage(output);
  return applyVoltage(commandedVoltage(), dt);
}

Status ServoMotor::setFollowerSetpoint(float setpoint) {
  return setTargetPosition(setpoint);
}

bool ServoMotor::followerSetpoint(float* setpoint) const {
  if (setpoint == 0) {
    return false;
  }
  *setpoint = requestedTarget_;
  return true;
}

bool Motor::followsSetpoint() const {
  return leader_ != 0 && followMode_ == FollowMode::setpoint;
}

}
}
