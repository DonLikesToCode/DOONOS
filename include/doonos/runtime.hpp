#pragma once

#include "doonos/config.hpp"
#include "doonos/hal/system.hpp"
#include "doonos/status.hpp"

#include <stdint.h>

namespace doonos {

static const uint32_t kRuntimeCheckpointLimitMilliseconds =
    config::kRuntimeCheckpointLimitMilliseconds;

class PeriodicTask {
 public:
  virtual ~PeriodicTask() {}
  virtual Status periodicUpdate(float dt) = 0;
};

class Scheduler {
 public:
  static const uint8_t kCapacity = config::kSchedulerCapacity;

  Status registerTask(PeriodicTask* task);
  void unregisterTask(PeriodicTask* task);
  Status runOnce(float dt);

 private:
  PeriodicTask* tasks_[kCapacity];
  uint8_t count_;
};

using RuntimeHooks = hal::SystemIO;

Scheduler& scheduler();
Status configureRuntime(const RuntimeHooks& hooks);
Status runtimeCheckpoint();
Status runBackgroundLoop();

}
