# PID and utility controllers

## Gains

```cpp
namespace doonos {
namespace control {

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

}
}
```

The terms are:

- `kP`: proportional position error
- `kI`: integral position error
- `kD`: derivative of position error
- `kF`: direct setpoint feedforward
- `kS`: static-feedforward direction
- `kV`: setpoint velocity feedforward
- `kA`: setpoint acceleration feedforward
- `kG`: gravity/feedforward multiplier

All gains must be finite. Aggregate member initialization must provide all
eight values.

```cpp compile
const doonos::control::Gains gains =
    {18.0f, 0.0f, 0.4f, 0.0f, 0.0f, 0.0f, 0.0f, 900.0f};
```

## PIDController

```cpp
namespace doonos {
namespace control {

class PIDController {
 public:
  explicit PIDController(const Gains& gains);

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

}
}
```

### constructor and configuration

The constructor accepts gains. `reset` clears integral and derivative state.
`setGains` validates all gains and changes them without clearing state. It
returns `Status::invalid_argument` for invalid gains. `gains()` returns the
current aggregate without modifying controller state.

`setOutputRange` requires finite minimum and maximum with minimum less than
maximum. `setIntegralZone` requires a non-negative finite zone.
`setIntegralLimit` requires a non-negative finite limit and clamps the current
integral into the new bound. `setTolerance` requires non-negative finite
position and velocity tolerances.

`setContinuousInput` enables shortest-path error handling over a finite range
where minimum is less than maximum. `disableContinuousInput` restores ordinary
setpoint-minus-measurement error.

### calculate

`calculate` requires a non-null output and finite setpoint, measurement, positive
`dt`, setpoint velocity, setpoint acceleration, gravity, and gains. It computes:

- proportional, integral, and derivative terms
- direct setpoint, static, velocity, acceleration, and gravity feedforward
- integral clamping and optional integral reset outside the integral zone
- output clamping to the configured range

```cpp compile
Gains gains = {2.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f};
PIDController pid(gains);
pid.setOutputRange(-12.0f, 12.0f);
float output = 0.0f;
Status status = pid.calculate(3.0f, 1.0f, 0.020f, 0.0f, 0.0f, 0.0f,
                              &output);
```

The first derivative sample is zero because no previous error exists.

### state access

`atSetpoint` returns true only after at least one successful calculation and
while absolute position error is within the position tolerance and absolute
derivative error is within the velocity tolerance. `positionError` and
`velocityError` return the latest errors; before a calculation they are zero.

## SlewRateLimiter

```cpp
namespace doonos {
namespace control {

class SlewRateLimiter {
 public:
  explicit SlewRateLimiter(float rateLimit, float initialValue = 0.0f);

  Status setRateLimit(float rateLimit);
  void reset(float value);
  Status calculate(float input, float dt, float* output);
  float value() const;
};

}
}
```

The constructor and `setRateLimit` require the public operation to have a
positive finite limit. `setRateLimit` rejects zero and negative limits.
`calculate` advances at most `rateLimit * dt` toward `input` and requires
`dt > 0`, finite input, and a non-null output.

```cpp compile
SlewRateLimiter limiter(2.0f);
float output = 0.0f;
Status status = limiter.calculate(10.0f, 0.25f, &output);
limiter.reset(0.0f);
```

## Debouncer

```cpp
namespace doonos {
namespace control {

class Debouncer {
 public:
  explicit Debouncer(float debounceSeconds, bool initialValue = false);

  Status calculate(bool input, float dt, bool* output);
  void reset(bool value);
  bool value() const;
};

}
}
```

`calculate` accepts finite, non-negative `dt` and debounce time. It emits the
debounced value after the candidate remains unchanged for at least the debounce
duration. `reset` immediately sets both accepted and candidate values.

```cpp compile
Debouncer debouncer(0.020f, false);
bool debounced = false;
Status status = debouncer.calculate(true, 0.010f, &debounced);
```

## tuning, telemetry, and replay

The PID API provides `Gains`, `setGains`, `calculate`, `atSetpoint`,
`positionError`, and `velocityError`. Callback-based telemetry recording and
replay are implemented separately in `doonos/telemetry.hpp`; they do not add a
concrete file, serial, or VEXos backend.

For the D1 sample and gain line formats, see
[Telemetry and replay](../TELEMETRY.md) and
[PID tuning, simulation, and diagnostics](../TUNING-SIMULATION.md).
