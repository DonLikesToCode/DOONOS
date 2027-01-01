#pragma once

#include "doonos/config.hpp"
#include "doonos/status.hpp"

#include <stdint.h>

namespace doonos {
namespace hal {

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

}
}
