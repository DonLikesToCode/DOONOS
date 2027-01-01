#pragma once

#include "doonos/config.hpp"

#include <stdint.h>

namespace doonos {
namespace detail {

inline bool isFinite(float value) {
  return __builtin_isfinite(value);
}

inline float absolute(float value) {
  return __builtin_fabsf(value);
}

inline float clamp(float value, float minimum, float maximum) {
  if (value < minimum) {
    return minimum;
  }
  if (value > maximum) {
    return maximum;
  }
  return value;
}

inline bool validRange(float minimum, float maximum) {
  return isFinite(minimum) && isFinite(maximum) && minimum < maximum;
}

inline float wrapAngle(float value, float center, float period) {
  if (!isFinite(value) || !isFinite(center) || !isFinite(period) ||
      period <= 0.0f) {
    return value;
  }
  float offset = value - center;
  if (!isFinite(offset)) {
    return offset;
  }
  const float halfPeriod = period * 0.5f;
  while (offset > halfPeriod) {
    offset -= period;
  }
  while (offset < -halfPeriod) {
    offset += period;
  }
  return center + offset;
}

inline bool validMotorPort(int8_t signedPort) {
  return signedPort != 0 &&
         signedPort >= config::kMinimumMotorPort &&
         signedPort <= config::kMaximumMotorPort;
}

inline bool validSmartPort(int8_t port) {
  return port >= config::kMinimumSmartPort &&
         port <= config::kMaximumSmartPort;
}

inline bool validThreeWirePort(char port) {
  return port >= config::kMinimumThreeWirePort &&
         port <= config::kMaximumThreeWirePort;
}

inline bool validController(uint8_t id) {
  return id == 1 || id == 2;
}

}
}
