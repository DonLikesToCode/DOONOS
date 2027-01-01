# motors

## gearsets and modes

```cpp
namespace doonos {
namespace hardware {

enum class Gearset : uint8_t { red, green, blue };
enum class MotorType : uint8_t { standard_11w, standard_5_5w };
enum class BrakeMode : uint8_t { coast, brake, hold };
enum class FollowMode : uint8_t { output, setpoint };

}
}
```

These enums describe the frontend configuration. They do not create a concrete
VEXos motor binding.

## MotorConfiguration

```cpp
struct MotorConfiguration {
  Gearset gearset;
  MotorType type;
  BrakeMode brakeMode;
  float currentLimitMilliamps;
  float voltageCompensationMillivolts;
};
```

Default motor construction uses coast brake mode, zero current limit, and zero
voltage compensation.

## MotorIO

```cpp
struct MotorIO {
  void* context;
  Status (*configure)(void* context, int8_t signedPort,
                      const MotorConfiguration* configuration);
  Status (*writeVoltage)(void* context, int8_t signedPort,
                         float millivolts);
  Status (*readPosition)(void* context, int8_t signedPort,
                         float* degrees);
};

Status installMotorIO(const MotorIO* io);
```

`installMotorIO` requires a non-null table and non-null `writeVoltage` and
`readPosition` callbacks. A null `configure` callback is accepted by installation
but configuration writes return `Status::unsupported`. The backend is process
global.

## Motor

```cpp
class Motor : public PeriodicTask {
 public:
  Motor(int8_t signedPort, Gearset gearset, MotorType type);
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
};
```

### constructor

Port must be in the range 1 through 21 or -1 through -21. Port 0 is invalid.
A negative port is preserved and is available through `signedPort`.

The constructor returns no status. An invalid port or scheduler-capacity error
is retained internally and surfaced by operations that check registration
status, such as `setVoltage` and `periodicUpdate`; check the status of calls
that return one.

### public methods

- `setVoltage`: finite value clamped to +/-12000 mV; rejects a motor that is
  currently configured as a follower.
- `setBrakeMode`: coast, brake, or hold.
- `setCurrentLimit`: finite, non-negative milliamps.
- `setVoltageCompensation`: finite 0 through 12000 mV.
- `setDeadband`: finite, non-negative millivolts.
- `setSlewRate`: finite, non-negative millivolts per second.
- `follow`: output or setpoint following. The leader cannot be the motor itself
  or part of a cycle. Setpoint following requires leader and follower setpoint
  support.
- `stop`: equivalent to `setVoltage(0.0f)`.
- `position`: writes degrees through the MotorIO callback.
- `commandedVoltage`: latest requested voltage before backend writing.
- `signedPort`: signed constructor port.
- `periodicUpdate`: validates `dt`, updates a follower, applies deadband and
  slew limiting, clamps voltage, and writes through the backend.

```cpp compile
MotorIO io = {&device, configureMotor, writeMotorVoltage, readMotorPosition};
installMotorIO(&io);

Motor leader(2, Gearset::green, MotorType::standard_11w);
Motor follower(-3, Gearset::green, MotorType::standard_11w);
MotorGroup group;

group.add(leader);
follower.follow(leader, true, FollowMode::output);
leader.setSlewRate(12000.0f);
group.setVoltage(5000.0f);
```

In output follow mode, the follower receives the negative leader voltage when
`invert` is true. In setpoint mode, the follower copies the leader's setpoint
with the inversion sign; it does not copy `commandedVoltage`.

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

`add` accepts at most 21 unique motors and reports duplicate motors as success.
The group itself is registered with the scheduler. `setVoltage` delegates to
every member and returns the first error while preserving that error if later
members also fail. `periodicUpdate` validates `dt`; it does not write voltages
itself. Member motors perform writes during their own periodic updates.

```cpp compile
MotorGroup drive;
drive.add(leftFront);
drive.add(rightFront);
drive.setVoltage(6000.0f);
drive.stop();
```

## ServoMotor

```cpp
class ServoMotor : public Motor {
 public:
  ServoMotor(int8_t signedPort, Gearset gearset, MotorType type,
             const control::Gains& gains);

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

`ServoMotor` adds a `PIDController` and target slew limiter. Construction
requires a valid motor port and gains.

- `setTargetPosition`: finite degrees and within enabled soft limits.
- `setSoftLimits`: finite minimum and maximum with minimum less than maximum;
  immediately clamps the requested target into the range.
- `setMoveRate`: positive finite degrees per second.
- `setControllerTolerance`: delegates to PID tolerance validation.
- `setControllerGains`: validates gains and updates the internal PID without
  clearing controller state.
- `controllerGains`: returns the internal PID gain aggregate.
- `measuredPosition`: returns the latest position read by `periodicUpdate`;
  returns `Status::not_configured` until a successful read has occurred.
- `atTarget`: true after PID reaches configured position and velocity tolerances.
- `targetPosition`: latest un-limited requested target.
- `periodicUpdate`: reads position, limits target rate, runs PID with gravity
  set to 1.0, and writes output voltage.

```cpp compile
const Gains armGains =
    {18.0f, 0.0f, 0.4f, 0.0f, 0.0f, 0.0f, 0.0f, 900.0f};
ServoMotor arm(7, Gearset::red, MotorType::standard_5_5w, armGains);
arm.setSoftLimits(0.0f, 120.0f);
arm.setMoveRate(45.0f);
arm.setControllerTolerance(1.0f, 2.0f);
arm.setTargetPosition(45.0f);
```

### follower behavior

`ServoMotor` supports `FollowMode::setpoint`. The leader exposes `targetPosition`
as its setpoint and an inverted follower sends an inverted setpoint.
Setpoint followers do not copy leader voltage in `periodicUpdate`.
Output-mode followers and ordinary motors copy leader voltage.
