#pragma once

#include "doonos/status.hpp"

#include <stdint.h>

namespace doonos {
namespace hal {

struct SystemCallbacks {
  void* context;
  bool (*shouldRun)(void* context);
  Status (*yieldToVexos)(void* context, uint32_t periodMilliseconds);
  uint32_t (*nowMilliseconds)(void* context);
  Status (*enterSafeIdle)(void* context, Status reason);

  SystemCallbacks(
      void* contextValue = 0,
      bool (*shouldRunValue)(void*) = 0,
      Status (*yieldToVexosValue)(void*, uint32_t) = 0,
      uint32_t (*nowMillisecondsValue)(void*) = 0,
      Status (*enterSafeIdleValue)(void*, Status) = 0)
      : context(contextValue),
        shouldRun(shouldRunValue),
        yieldToVexos(yieldToVexosValue),
        nowMilliseconds(nowMillisecondsValue),
        enterSafeIdle(enterSafeIdleValue) {}
};

using SystemIO = SystemCallbacks;

}
}
