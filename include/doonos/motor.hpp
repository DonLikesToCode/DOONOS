#pragma once

#include "doonos/pid.hpp"
#include "doonos/runtime.hpp"

#include <stdint.h>

namespace doonos {
namespace hardware {

enum class Gearset : uint8_t {
  red,
  green,
  blue
};

enum class MotorType : uint8_t {
  standard_11w,
  standard_5_5w
};

enum class BrakeMode : uint8_t {
  coast,
  brake,
  hold
};

enum class FollowMode : uint8_t {
  output,
  setpoint
};

struct MotorConfiguration {
  Gearset gearset;
  MotorType type;
  BrakeMode brakeMode;
  float currentLimitMilliamps;
  float voltageCompensationMillivolts;
};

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

 protected:
  virtual Status setFollowerSetpoint(float setpoint);
  virtual bool followerSetpoint(float* setpoint) const;
  Status applyVoltage(float millivolts, float dt);
  Status updateFollower(float* voltage, bool* handled);
  void setInternalVoltage(float millivolts);
  bool followsSetpoint() const;

 private:
  int8_t signedPort_;
  MotorConfiguration configuration_;
  Motor* leader_;
  FollowMode followMode_;
  float commandedVoltage_;
  float appliedVoltage_;
  float deadbandMillivolts_;
  float slewRate_;
  bool invertFollower_;
  bool configurationDirty_;
  Status registrationStatus_;
};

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

 private:
  Motor* motors_[kMaxMotors];
  uint8_t count_;
  Status registrationStatus_;
};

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

 protected:
  Status setFollowerSetpoint(float setpoint) override;
  bool followerSetpoint(float* setpoint) const override;

 private:
  control::PIDController controller_;
  control::SlewRateLimiter targetLimiter_;
  float requestedTarget_;
  float minimumDegrees_;
  float maximumDegrees_;
  float measuredPosition_;
  bool softLimitsEnabled_;
  bool hasMeasuredPosition_;
  Status controllerStatus_;
};

}
}
