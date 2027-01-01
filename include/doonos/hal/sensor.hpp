#pragma once

#include "doonos/status.hpp"

#include <stdint.h>

namespace doonos {
namespace hal {

enum class SensorKind : uint8_t {
  inertial,
  rotation,
  optical,
  distance,
  gps,
  vision
};

enum class SensorProperty : uint8_t {
  heading,
  rotation,
  acceleration,
  position,
  velocity,
  hue,
  proximity,
  distance,
  x,
  y,
  object_count,
  object_x,
  object_y
};

struct SensorIO {
  void* context;
  Status (*read)(void* context, int8_t port, SensorKind kind,
                 SensorProperty property, uint8_t objectIndex, float* value);
  Status (*calibrate)(void* context, int8_t port, SensorKind kind);
};

enum class ControllerAxis : uint8_t {
  left_x,
  left_y,
  right_x,
  right_y
};

enum class ControllerButtonId : uint8_t {
  a,
  b,
  x,
  y,
  l1,
  l2,
  r1,
  r2,
  up,
  down,
  left,
  right
};

struct ControllerIO {
  void* context;
  Status (*readAxis)(void* context, uint8_t controller,
                     ControllerAxis axis, float* value);
  Status (*readButton)(void* context, uint8_t controller,
                       ControllerButtonId button, bool* value);
  Status (*rumble)(void* context, uint8_t controller, const char* pattern);
  Status (*connected)(void* context, uint8_t controller, bool* value);
};

struct RadioLinkIO {
  void* context;
  Status (*connected)(void* context, bool* value);
};

}
}
