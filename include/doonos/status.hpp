#pragma once

#include <stdint.h>

namespace doonos {

enum class Status : uint8_t {
  ok,
  invalid_argument,
  not_configured,
  unsupported,
  capacity_exceeded,
  device_error
};

}
