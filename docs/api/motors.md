# Motors

## Gearset, cartridge, and brake enums

```cpp
enum class Gearset : uint8_t { red, green, blue };
enum class MotorType : uint8_t { standard_11w, standard_5_5w };
enum class BrakeMode : uint8_t { coast, brake, hold };
enum class FollowMode : uint8_t { output, setpoint };
```

`Gearset` selects red, green, or blue gearing. `MotorType` distinguishes the
11 W and 5.5 W motor families. These selections are passed to the installed
motor callback as `MotorConfiguration`.

## I/O backend

```cpp
struct MotorConfiguration {
  Gearset gearset;
  MotorType type;
  BrakeMode brakeMode;
  float currentLimitMilliamps;
  float voltageCompensationMillivolts;
};

struct MotorIO {
  void* context;
  Status (*configure)(void*, int8_t, const MotorConfiguration*);
  Status (*writeVoltage)(void*, int8_t, float millivolts);
  Status (*readPosition)(void*, int8_t, float* degrees);
};

Status installMotorIO(const MotorIO* io);
```

Install the callback table before constructing motors. The configuration,
voltage, and position callbacks receive the signed port and application
context. The `configure` callback is optional; without it, a configuration
write returns `Status::unsupported`.

## Motor

```cpp
struct MotorConfig {
  Gearset gearset;
  MotorType type;
  BrakeMode brakeMode;
  float currentLimitMilliamps;
  float voltageCompensationMillivolts;
  float deadbandMillivolts;
  float slewRateMillivoltsPerSecond;

  MotorConfig(Gearset gearset = Gearset::green,
              MotorType type = MotorType::standard_11w);
};
```

`MotorConfig` groups initial motor and runtime settings. The original
gearset/type constructor delegates to the configuration overload.

```cpp
class Motor : public PeriodicTask {
 public:
  Motor(int8_t signedPort, Gearset gearset, MotorType type);
  Motor(int8_t signedPort, const MotorConfig& configuration);
  virtual ~Motor();

  Status setVoltage(float millivolts);
  Status setBrakeMode(BrakeMode mode);
  Status setCurrentLimit(float milliamps);
  Status setVoltageCompensation(float millivolts);
  Status setDeadband(float millivolts);
  Status setSlewRate(float millivoltsPerSecond);
  Status follow(Motor& leader, bool invert = false,
                FollowMode mode = FollowMode::output);
  Status stop();
  Status position(float* degrees);
  float commandedVoltage() const;
  int8_t signedPort() const;
  Status periodicUpdate(float dt) override;

 protected:
  virtual Status processVoltage(float requestedMillivolts, float dt,
                                float* outputMillivolts) const;
};
```

Override `processVoltage` to customize motor output or add feedforward. Its
default implementation passes the requested voltage through.

Ports range from `1` through `21`; a negative port marks reversed orientation.
Port zero and values outside that range are invalid. The sign is preserved in
the callback argument.

| Method | Behavior |
| --- | --- |
| `setVoltage` | Sets a finite request, clamped to ±12000 mV |
| `setBrakeMode` | Selects coast, brake, or hold |
| `setCurrentLimit` | Sets a finite, non-negative current limit |
| `setVoltageCompensation` | Sets a finite value from 0 to 12000 mV |
| `setDeadband` | Sets a finite, non-negative voltage deadband |
| `setSlewRate` | Sets a finite, non-negative ramp rate in mV/s |
| `follow` | Mirrors a leader's output or supported setpoint |
| `stop` | Requests zero voltage |
| `position` | Reads position in degrees through `MotorIO` |
| `commandedVoltage` | Returns the latest requested voltage |
| `signedPort` | Returns the constructor port, including its sign |
| `periodicUpdate` | Updates followers and writes the bounded motor request |

The defaults are coast braking, no current limit, and no voltage compensation.
`Motor` registers itself with the scheduler during construction. Port and
scheduler registration errors are returned by operations such as `setVoltage`,
`position`, and `periodicUpdate`.

```cpp compile
Motor left(2, Gearset::green, MotorType::standard_11w);
Motor right(-3, Gearset::green, MotorType::standard_11w);
left.setSlewRate(12000.0f);
right.setSlewRate(12000.0f);
right.follow(left, true);
left.setVoltage(5000.0f);
```

`FollowMode::output` mirrors commanded voltage. `FollowMode::setpoint` copies
the leader's setpoint when both motors support setpoint following. A motor
cannot follow itself or create a follower cycle.

## MotorGroup

```cpp
class MotorGroup : public PeriodicTask {
 public:
  static const uint8_t kMaxMotors = 21;

  MotorGroup();
  ~MotorGroup() override;
  Status add(Motor& motor);
  Status setVoltage(float millivolts);
  Status stop();
  uint8_t size() const;
  Status periodicUpdate(float dt) override;
};
```

`add` stores up to 21 unique motors. Adding the same motor twice succeeds
without adding a duplicate. `setVoltage` sends the same request to every
member and returns the first error. `stop` requests zero voltage. The group is
scheduled automatically; its periodic update validates elapsed time.

```cpp compile
MotorGroup drive;
drive.add(leftFront);
drive.add(rightFront);
drive.setVoltage(6000.0f);
drive.stop();
```

## ServoMotor

```cpp
struct ServoConfig {
  MotorConfig motor;
  control::PidConfig controller;
  float moveRateDegreesPerSecond;
  bool softLimitsEnabled;
  float minimumDegrees;
  float maximumDegrees;

  ServoConfig();
  ServoConfig(const MotorConfig& motor,
              const control::PidConfig& controller);
  ServoConfig(Gearset gearset, MotorType type,
              const control::Gains& gains);
};

class ServoMotor : public Motor {
 public:
  ServoMotor(int8_t signedPort, Gearset gearset, MotorType type,
             const control::Gains& gains);
  ServoMotor(int8_t signedPort, const ServoConfig& configuration);

  Status setTargetPosition(float degrees);
  Status setSoftLimits(float minimumDegrees, float maximumDegrees);
  Status setMoveRate(float degreesPerSecond);
  Status setControllerTolerance(float position, float velocity);
  Status setControllerGains(const control::Gains& gains);
  const control::Gains& controllerGains() const;
  Status measuredPosition(float* degrees) const;
  bool atTarget() const;
  float targetPosition() const;
  Status periodicUpdate(float dt) override;
};
```

`ServoConfig` combines motor and PID configuration with an initial target rate
and optional soft limits. The gains-based constructor remains available and
delegates to the configuration overload.

`ServoMotor` combines a motor, PID controller, and target slew limiter.
Periodic updates read position, ramp the target, calculate output, and write
voltage. The controller receives a gravity input of `1.0`.

| Method | Behavior |
| --- | --- |
| `setTargetPosition` | Sets a finite target within active soft limits |
| `setSoftLimits` | Enables a finite increasing range and clamps the target |
| `setMoveRate` | Sets the positive target rate in degrees per second |
| `setControllerTolerance` | Sets PID position and velocity tolerances |
| `setControllerGains` | Validates and updates all eight gains |
| `controllerGains` | Returns the active gain aggregate |
| `measuredPosition` | Returns the latest measured position |
| `atTarget` | Checks the PID setpoint tolerances |
| `targetPosition` | Returns the requested, unslewed target |

```cpp compile
Gains armGains = {18.0f, 0.0f, 0.4f, 0.0f, 0.0f, 0.0f, 0.0f, 900.0f};
ServoMotor arm(7, Gearset::red, MotorType::standard_5_5w, armGains);
arm.setSoftLimits(0.0f, 120.0f);
arm.setMoveRate(45.0f);
arm.setControllerTolerance(1.0f, 2.0f);
arm.setTargetPosition(45.0f);
```

`ServoMotor` can follow another motor's output or setpoint through the
inherited `follow` method.
