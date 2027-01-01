#include "doonos/pid.hpp"

#define CHECK(value)            \
  do {                          \
    if (!(value)) return __LINE__; \
  } while (false)

int main() {
  using doonos::control::Debouncer;
  using doonos::control::Gains;
  using doonos::control::PIDController;
  using doonos::control::SlewRateLimiter;
  using doonos::control::Status;

  Gains gains = {2.0f, 0.0f, 0.0f, 1.0f, 0.0f,
                 0.0f, 0.0f, 0.0f};
  PIDController pid(gains);
  float output = 0.0f;
  CHECK(pid.calculate(3.0f, 1.0f, 0.02f, 0.0f, 0.0f, 0.0f, &output) ==
        Status::ok);
  CHECK(output == 7.0f);
  CHECK(pid.setOutputRange(-5.0f, 5.0f) == Status::ok);
  CHECK(pid.calculate(3.0f, 1.0f, 0.02f, 0.0f, 0.0f, 0.0f, &output) ==
        Status::ok);
  CHECK(output == 5.0f);
  CHECK(pid.setTolerance(0.01f, 0.1f) == Status::ok);
  pid.reset();
  CHECK(pid.calculate(1.0f, 0.999f, 0.02f, 0.0f, 0.0f, 0.0f, &output) ==
        Status::ok);
  CHECK(pid.atSetpoint());
  CHECK(pid.calculate(1.0f, 0.98f, 0.02f, 0.0f, 0.0f, 0.0f, &output) ==
        Status::ok);
  CHECK(!pid.atSetpoint());

  Gains integralGains = {0.0f, 1.0f, 0.0f, 0.0f,
                         0.0f, 0.0f, 0.0f, 0.0f};
  PIDController integralPid(integralGains);
  CHECK(integralPid.setIntegralZone(2.0f) == Status::ok);
  CHECK(integralPid.setIntegralLimit(1.0f) == Status::ok);
  CHECK(integralPid.calculate(1.0f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f,
                              &output) == Status::ok);
  CHECK(output == 0.5f);
  CHECK(integralPid.calculate(1.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
                              &output) == Status::ok);
  CHECK(output == 1.0f);
  CHECK(integralPid.calculate(4.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
                              &output) == Status::ok);
  CHECK(output == 0.0f);

  Gains continuousGains = {1.0f, 0.0f, 0.0f, 0.0f,
                           0.0f, 0.0f, 0.0f, 0.0f};
  PIDController continuousPid(continuousGains);
  CHECK(continuousPid.setContinuousInput(0.0f, 360.0f) == Status::ok);
  CHECK(continuousPid.calculate(1.0f, 359.0f, 0.02f, 0.0f, 0.0f, 0.0f,
                                &output) == Status::ok);
  CHECK(output == 2.0f);

  doonos::control::PidConfig pidConfig(continuousGains);
  pidConfig.outputMinimum = -1.0f;
  pidConfig.outputMaximum = 1.0f;
  pidConfig.continuous = true;
  pidConfig.continuousMinimum = 0.0f;
  pidConfig.continuousMaximum = 360.0f;
  PIDController configuredPid(pidConfig);
  CHECK(configuredPid.calculate(1.0f, 359.0f, 0.02f, 0.0f, 0.0f, 0.0f,
                                &output) == Status::ok);
  CHECK(output == 1.0f);
  CHECK(configuredPid.positionError() == 2.0f);

  pidConfig.continuousMaximum = pidConfig.continuousMinimum;
  PIDController invalidConfigPid(pidConfig);
  CHECK(invalidConfigPid.calculate(1.0f, 0.0f, 0.02f, 0.0f, 0.0f, 0.0f,
                                   &output) == Status::invalid_argument);

  Gains feedforwardGains = {1.0f, 0.0f, 0.0f, 1.0f, 1.0f,
                            1.0f, 1.0f, 1.0f};
  PIDController feedforwardPid(feedforwardGains);
  CHECK(feedforwardPid.calculate(2.0f, 1.0f, 0.1f, 3.0f, 4.0f, -1.0f,
                                 &output) == Status::ok);
  CHECK(output == 10.0f);

  SlewRateLimiter limiter(2.0f);
  CHECK(limiter.calculate(10.0f, 0.25f, &output) == Status::ok);
  CHECK(output == 0.5f);
  CHECK(limiter.calculate(-10.0f, 0.25f, &output) == Status::ok);
  CHECK(output == 0.0f);

  Debouncer debouncer(0.1f);
  bool state = false;
  CHECK(debouncer.calculate(true, 0.05f, &state) == Status::ok);
  CHECK(!state);
  CHECK(debouncer.calculate(true, 0.05f, &state) == Status::ok);
  CHECK(state);
  CHECK(debouncer.calculate(false, 0.05f, &state) == Status::ok);
  CHECK(state);
  CHECK(debouncer.calculate(false, 0.05f, &state) == Status::ok);
  CHECK(!state);

  CHECK(pid.calculate(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &output) ==
        Status::invalid_argument);
  return 0;
}
