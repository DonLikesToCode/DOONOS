#pragma once

#include "doonos/status.hpp"

#include <stdint.h>

namespace doonos {
namespace hal {

struct ThreeWireIO {
  void* context;
  Status (*readDigital)(void* context, char port, bool* value);
  Status (*writeDigital)(void* context, char port, bool value);
  Status (*readAnalog)(void* context, char port, int32_t* value);
  Status (*readEncoder)(void* context, char portA, char portB,
                        int32_t* counts);
};

}
}
