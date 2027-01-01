#pragma once

#include "doonos/status.hpp"

namespace doonos {
namespace control {

using Status = doonos::Status;

struct Gains {
  float kP;
  float kI;
  float kD;
  float kF;
  float kS;
  float kV;
  float kA;
  float kG;
};

struct PidConfig {
  Gains gains;
  float outputMinimum;
  float outputMaximum;
  float integralZone;
  float integralLimit;
  float positionTolerance;
  float velocityTolerance;
  float continuousMinimum;
  float continuousMaximum;
  bool continuous;

  PidConfig();
  explicit PidConfig(const Gains& gains);
};

class PIDController {
 public:
  explicit PIDController(const Gains& gains);
  explicit PIDController(const PidConfig& configuration);

  void reset();
  Status setGains(const Gains& gains);
  const Gains& gains() const;
  Status setOutputRange(float minimum, float maximum);
  Status setIntegralZone(float zone);
  Status setIntegralLimit(float limit);
  Status setTolerance(float position, float velocity);
  Status setContinuousInput(float minimum, float maximum);
  void disableContinuousInput();

  Status calculate(float setpoint, float measurement, float dt,
                   float setpointVelocity, float setpointAcceleration,
                   float gravity, float* output);
  bool atSetpoint() const;
  float positionError() const;
  float velocityError() const;

 private:
   bool validConfiguration() const;

  Gains gains_;
  float outputMinimum_;
  float outputMaximum_;
  float integralZone_;
  float integralLimit_;
  float positionTolerance_;
  float velocityTolerance_;
  float continuousMinimum_;
  float continuousMaximum_;
  float integral_;
  float previousError_;
  float positionError_;
  float velocityError_;
  bool continuous_;
  bool initialized_;
};

class SlewRateLimiter {
 public:
  explicit SlewRateLimiter(float rateLimit, float initialValue = 0.0f);

  Status setRateLimit(float rateLimit);
  void reset(float value);
  Status calculate(float input, float dt, float* output);
  float value() const;

 private:
  float rateLimit_;
  float value_;
};

class Debouncer {
 public:
  explicit Debouncer(float debounceSeconds, bool initialValue = false);

  Status calculate(bool input, float dt, bool* output);
  void reset(bool value);
  bool value() const;

 private:
  float debounceSeconds_;
  float elapsed_;
  bool value_;
  bool candidate_;
};

}
}
