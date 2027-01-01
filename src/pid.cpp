#include "doonos/pid.hpp"

#include "doonos/detail/helpers.hpp"

namespace doonos {
namespace control {
namespace {

using detail::absolute;
using detail::clamp;
using detail::isFinite;

float sign(float value) {
  if (value > 0.0f) {
    return 1.0f;
  }
  if (value < 0.0f) {
    return -1.0f;
  }
  return 0.0f;
}

bool validGains(const Gains& gains) {
  return isFinite(gains.kP) && isFinite(gains.kI) && isFinite(gains.kD) &&
         isFinite(gains.kF) && isFinite(gains.kS) && isFinite(gains.kV) &&
         isFinite(gains.kA) && isFinite(gains.kG);
}

}

PidConfig::PidConfig()
    : PidConfig(Gains{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f}) {}

PidConfig::PidConfig(const Gains& configuredGains)
    : gains(configuredGains),
      outputMinimum(-1.0e30f),
      outputMaximum(1.0e30f),
      integralZone(0.0f),
      integralLimit(1.0e30f),
      positionTolerance(0.0f),
      velocityTolerance(1.0e30f),
      continuousMinimum(0.0f),
      continuousMaximum(0.0f),
      continuous(false) {}

PIDController::PIDController(const Gains& gains)
    : PIDController(PidConfig(gains)) {}

PIDController::PIDController(const PidConfig& configuration)
    : gains_(configuration.gains),
      outputMinimum_(configuration.outputMinimum),
      outputMaximum_(configuration.outputMaximum),
      integralZone_(configuration.integralZone),
      integralLimit_(configuration.integralLimit),
      positionTolerance_(configuration.positionTolerance),
      velocityTolerance_(configuration.velocityTolerance),
      continuousMinimum_(configuration.continuousMinimum),
      continuousMaximum_(configuration.continuousMaximum),
      integral_(0.0f),
      previousError_(0.0f),
      positionError_(0.0f),
      velocityError_(0.0f),
      continuous_(configuration.continuous),
      initialized_(false) {}

void PIDController::reset() {
  integral_ = 0.0f;
  previousError_ = 0.0f;
  positionError_ = 0.0f;
  velocityError_ = 0.0f;
  initialized_ = false;
}

Status PIDController::setGains(const Gains& gains) {
  if (!validGains(gains)) {
    return Status::invalid_argument;
  }
  gains_ = gains;
  return Status::ok;
}

const Gains& PIDController::gains() const {
  return gains_;
}

bool PIDController::validConfiguration() const {
  return validGains(gains_) &&
         detail::validRange(outputMinimum_, outputMaximum_) &&
         isFinite(integralZone_) && integralZone_ >= 0.0f &&
         isFinite(integralLimit_) && integralLimit_ >= 0.0f &&
         isFinite(positionTolerance_) && positionTolerance_ >= 0.0f &&
         isFinite(velocityTolerance_) && velocityTolerance_ >= 0.0f &&
         (!continuous_ ||
          detail::validRange(continuousMinimum_, continuousMaximum_));
}

Status PIDController::setOutputRange(float minimum, float maximum) {
  if (!detail::validRange(minimum, maximum)) {
    return Status::invalid_argument;
  }
  outputMinimum_ = minimum;
  outputMaximum_ = maximum;
  return Status::ok;
}

Status PIDController::setIntegralZone(float zone) {
  if (!isFinite(zone) || zone < 0.0f) {
    return Status::invalid_argument;
  }
  integralZone_ = zone;
  return Status::ok;
}

Status PIDController::setIntegralLimit(float limit) {
  if (!isFinite(limit) || limit < 0.0f) {
    return Status::invalid_argument;
  }
  integralLimit_ = limit;
  integral_ = clamp(integral_, -limit, limit);
  return Status::ok;
}

Status PIDController::setTolerance(float position, float velocity) {
  if (!isFinite(position) || !isFinite(velocity) || position < 0.0f ||
      velocity < 0.0f) {
    return Status::invalid_argument;
  }
  positionTolerance_ = position;
  velocityTolerance_ = velocity;
  return Status::ok;
}

Status PIDController::setContinuousInput(float minimum, float maximum) {
  if (!detail::validRange(minimum, maximum)) {
    return Status::invalid_argument;
  }
  continuousMinimum_ = minimum;
  continuousMaximum_ = maximum;
  continuous_ = true;
  return Status::ok;
}

void PIDController::disableContinuousInput() {
  continuous_ = false;
}

Status PIDController::calculate(float setpoint, float measurement, float dt,
                                float setpointVelocity,
                                float setpointAcceleration, float gravity,
                                float* output) {
  if (output == 0 || !isFinite(setpoint) || !isFinite(measurement) ||
      !isFinite(dt) || dt <= 0.0f || !isFinite(setpointVelocity) ||
      !isFinite(setpointAcceleration) || !isFinite(gravity) ||
      !validConfiguration()) {
    return Status::invalid_argument;
  }

  float error = setpoint - measurement;
  if (continuous_) {
    const float range = continuousMaximum_ - continuousMinimum_;
    error = detail::wrapAngle(error, 0.0f, range);
  }

  const float derivative = initialized_ ? (error - previousError_) / dt : 0.0f;
  if (!isFinite(error) || !isFinite(derivative)) {
    return Status::invalid_argument;
  }

  float nextIntegral = integral_;
  if (integralZone_ > 0.0f && absolute(error) > integralZone_) {
    nextIntegral = 0.0f;
  } else {
    nextIntegral = clamp(integral_ + error * dt, -integralLimit_,
                         integralLimit_);
  }

  float staticDirection = sign(setpointVelocity);
  if (staticDirection == 0.0f) {
    staticDirection = sign(error);
  }

  const float feedforward =
      gains_.kF * setpoint + gains_.kS * staticDirection +
      gains_.kV * setpointVelocity +
      gains_.kA * setpointAcceleration + gains_.kG * gravity;
  const float calculated = gains_.kP * error + gains_.kI * nextIntegral +
                           gains_.kD * derivative + feedforward;
  if (!isFinite(nextIntegral) || !isFinite(calculated)) {
    return Status::invalid_argument;
  }

  integral_ = nextIntegral;
  positionError_ = error;
  velocityError_ = derivative;
  previousError_ = error;
  initialized_ = true;
  *output = clamp(calculated, outputMinimum_, outputMaximum_);
  return Status::ok;
}

bool PIDController::atSetpoint() const {
  return initialized_ && absolute(positionError_) <= positionTolerance_ &&
         absolute(velocityError_) <= velocityTolerance_;
}

float PIDController::positionError() const {
  return positionError_;
}

float PIDController::velocityError() const {
  return velocityError_;
}

SlewRateLimiter::SlewRateLimiter(float rateLimit, float initialValue)
    : rateLimit_(rateLimit), value_(initialValue) {}

Status SlewRateLimiter::setRateLimit(float rateLimit) {
  if (!isFinite(rateLimit) || rateLimit <= 0.0f) {
    return Status::invalid_argument;
  }
  rateLimit_ = rateLimit;
  return Status::ok;
}

void SlewRateLimiter::reset(float value) {
  value_ = value;
}

Status SlewRateLimiter::calculate(float input, float dt, float* output) {
  if (output == 0 || !isFinite(input) || !isFinite(dt) || dt <= 0.0f ||
      !isFinite(rateLimit_) || rateLimit_ <= 0.0f) {
    return Status::invalid_argument;
  }

  const float maximumDelta = rateLimit_ * dt;
  value_ += clamp(input - value_, -maximumDelta, maximumDelta);
  *output = value_;
  return Status::ok;
}

float SlewRateLimiter::value() const {
  return value_;
}

Debouncer::Debouncer(float debounceSeconds, bool initialValue)
    : debounceSeconds_(debounceSeconds),
      elapsed_(0.0f),
      value_(initialValue),
      candidate_(initialValue) {}

Status Debouncer::calculate(bool input, float dt, bool* output) {
  if (output == 0 || !isFinite(dt) || dt < 0.0f ||
      !isFinite(debounceSeconds_) ||
      debounceSeconds_ < 0.0f) {
    return Status::invalid_argument;
  }

  if (input == value_) {
    candidate_ = value_;
    elapsed_ = 0.0f;
  } else {
    if (input != candidate_) {
      candidate_ = input;
      elapsed_ = 0.0f;
    }
    elapsed_ += dt;
    if (elapsed_ >= debounceSeconds_) {
      value_ = candidate_;
      elapsed_ = 0.0f;
    }
  }

  *output = value_;
  return Status::ok;
}

void Debouncer::reset(bool value) {
  value_ = value;
  candidate_ = value;
  elapsed_ = 0.0f;
}

bool Debouncer::value() const {
  return value_;
}

}
}
