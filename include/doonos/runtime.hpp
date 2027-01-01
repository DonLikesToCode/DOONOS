#pragma once

#include "doonos/status.hpp"

#include <stdint.h>

namespace doonos {

class PeriodicTask {
 public:
  virtual ~PeriodicTask() {}
  virtual Status periodicUpdate(float dt) = 0;
};

class Scheduler {
 public:
  static const uint8_t kCapacity = 64;

  Status registerTask(PeriodicTask* task);
  void unregisterTask(PeriodicTask* task);
  Status runOnce(float dt);

 private:
  PeriodicTask* tasks_[kCapacity];
  uint8_t count_;
};

struct RuntimeHooks {
  void* context;
  bool (*shouldRun)(void* context);
  Status (*yieldToVexos)(void* context, uint32_t periodMilliseconds);
};

Scheduler& scheduler();
Status configureRuntime(const RuntimeHooks& hooks);
Status runBackgroundLoop();

}
