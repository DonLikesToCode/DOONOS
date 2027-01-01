#pragma once

#include "doonos/config.hpp"
#include "doonos/hal/motor.hpp"
#include "doonos/pid.hpp"
#include "doonos/runtime.hpp"

#include <stdint.h>

namespace doonos {
namespace hardware {

using Gearset = hal::Gearset;
using MotorType = hal::MotorType;
using BrakeMode = hal::BrakeMode;
using FollowMode = hal::FollowMode;
using MotorConfiguration = hal::MotorConfiguration;
using MotorIO = hal::MotorIO;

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

Status installMotorIO(const MotorIO* io);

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
  virtual Status setFollowerSetpoint(float setpoint);
  virtual bool followerSetpoint(float* setpoint) const;
  virtual Status processVoltage(float requestedMillivolts, float dt,
                               float* outputMillivolts) const;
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
  static const uint8_t kMaxMotors = config::kMotorGroupCapacity;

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
  ServoConfig(Gearset gearset, MotorType type, const control::Gains& gains);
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
