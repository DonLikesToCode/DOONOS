# PID and control

## Gains

`doonos::control::Gains` stores the eight controller and feedforward terms:

```cpp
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
```

| Gain | Contribution |
| --- | --- |
| `kP` | Position error |
| `kI` | Accumulated position error |
| `kD` | Rate of position error |
| `kF` | Setpoint |
| `kS` | Static direction |
| `kV` | Setpoint velocity |
| `kA` | Setpoint acceleration |
| `kG` | Gravity input |

```cpp compile
Gains gains = {18.0f, 0.0f, 0.4f, 0.0f, 0.2f, 0.0f, 0.0f, 900.0f};
PIDController controller(gains);
```

The aggregate order is `kP, kI, kD, kF, kS, kV, kA, kG`. Supply finite
values. `setGains` validates the full aggregate.

## PIDController

```cpp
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
};
```

`PidConfig` separates initial controller settings from calculation state.
Its gains-taking constructor uses the same defaults as the original
`PIDController(Gains)` constructor. Configuration fields may be adjusted before
constructing the controller.

- `setOutputRange` clamps the final output to a finite minimum and maximum.
- `setIntegralZone` clears accumulated error while the absolute position error
  is outside a positive zone. A zone of zero disables zone clearing.
- `setIntegralLimit` caps the integral term symmetrically.
- `setTolerance` configures the position and velocity thresholds for
  `atSetpoint()`.
- `setContinuousInput` wraps error to the shortest path across the selected
  range, useful for headings and angles.
- `reset` clears integral, derivative, and error history.
- `calculate` accepts setpoint, measurement, elapsed seconds, setpoint velocity
  and acceleration, a gravity input, and an output pointer.

The initial output range is effectively unbounded. The integral zone starts
disabled, the integral cap starts at a large finite value, and the initial
position tolerance is zero.

The result combines PID output with
`kF * setpoint + kS * direction + kV * velocity + kA * acceleration + kG * gravity`.
Static direction follows setpoint velocity, or position error when velocity is
zero. The first derivative sample is zero.

```cpp compile
Gains gains = {2.0f, 0.1f, 0.05f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
PIDController pid(gains);
pid.setOutputRange(-12.0f, 12.0f);
pid.setIntegralZone(20.0f);
pid.setIntegralLimit(4.0f);
pid.setTolerance(1.0f, 2.0f);

float output = 0.0f;
Status status =
    pid.calculate(90.0f, 20.0f, 0.010f, 0.0f, 0.0f, 0.0f, &output);
bool settled = pid.atSetpoint();
```

`atSetpoint()` becomes true after a successful calculation when both configured
tolerances are met. `positionError()` and `velocityError()` return the latest
errors.

### Continuous angles

For a degree heading, configure one full rotation:

```cpp compile
Gains gains = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
PIDController heading(gains);
heading.setContinuousInput(-180.0f, 180.0f);
```

An error from `179` to `-179` is treated as a two-degree turn, not a full
rotation.

## SlewRateLimiter

```cpp
class SlewRateLimiter {
 public:
  explicit SlewRateLimiter(float rateLimit, float initialValue = 0.0f);

  Status setRateLimit(float rateLimit);
  void reset(float value);
  Status calculate(float input, float dt, float* output);
  float value() const;
};
```

`calculate` moves toward the input by at most `rateLimit * dt`. Rate limits
must be positive and finite; elapsed time must be positive.

```cpp compile
SlewRateLimiter limiter(2.0f);
float limited = 0.0f;
limiter.calculate(10.0f, 0.25f, &limited);
```

## Debouncer

```cpp
class Debouncer {
 public:
  explicit Debouncer(float debounceSeconds, bool initialValue = false);

  Status calculate(bool input, float dt, bool* output);
  void reset(bool value);
  bool value() const;
};
```

`calculate` changes its output after the candidate input has remained stable
for the configured duration.
