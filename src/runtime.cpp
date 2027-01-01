#include "doonos/runtime.hpp"

namespace doonos {
namespace {

Scheduler globalScheduler;
RuntimeHooks globalHooks = {};
bool hooksConfigured = false;

}

Status Scheduler::registerTask(PeriodicTask* task) {
  if (task == 0) {
    return Status::invalid_argument;
  }
  for (uint8_t i = 0; i < count_; ++i) {
    if (tasks_[i] == task) {
      return Status::ok;
    }
  }
  if (count_ == kCapacity) {
    return Status::capacity_exceeded;
  }
  tasks_[count_++] = task;
  return Status::ok;
}

void Scheduler::unregisterTask(PeriodicTask* task) {
  for (uint8_t i = 0; i < count_; ++i) {
    if (tasks_[i] == task) {
      for (uint8_t j = i; j + 1 < count_; ++j) {
        tasks_[j] = tasks_[j + 1];
      }
      tasks_[--count_] = 0;
      return;
    }
  }
}

Status Scheduler::runOnce(float dt) {
  if (__builtin_isfinite(dt) == 0 || dt <= 0.0f) {
    return Status::invalid_argument;
  }
  Status result = Status::ok;
  for (uint8_t i = 0; i < count_; ++i) {
    const Status status = tasks_[i]->periodicUpdate(dt);
    if (status != Status::ok && result == Status::ok) {
      result = status;
    }
  }
  return result;
}

Scheduler& scheduler() {
  return globalScheduler;
}

Status configureRuntime(const RuntimeHooks& hooks) {
  if (hooks.shouldRun == 0 || hooks.yieldToVexos == 0) {
    return Status::invalid_argument;
  }
  globalHooks = hooks;
  hooksConfigured = true;
  return Status::ok;
}

Status runBackgroundLoop() {
  if (!hooksConfigured) {
    return Status::not_configured;
  }
  for (;;) {
    if (!globalHooks.shouldRun(globalHooks.context)) {
      return Status::ok;
    }
    const Status updateStatus = globalScheduler.runOnce(0.010f);
    if (updateStatus != Status::ok) {
      return updateStatus;
    }
    const Status yieldStatus =
        globalHooks.yieldToVexos(globalHooks.context, 10);
    if (yieldStatus != Status::ok) {
      return yieldStatus;
    }
  }
}

}
