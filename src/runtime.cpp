#include "doonos/runtime.hpp"

namespace doonos {
namespace {

Scheduler globalScheduler;
RuntimeHooks globalHooks = {};
bool hooksConfigured = false;
bool runtimeActive = false;
bool checkpointArmed = false;
uint32_t checkpointTime = 0;
Status checkpointFailure = Status::ok;

Status checkCheckpointLimit() {
  const uint32_t now = globalHooks.nowMilliseconds(globalHooks.context);
  if (now - checkpointTime > config::kRuntimeCheckpointLimitMilliseconds) {
    return Status::device_error;
  }
  checkpointTime = now;
  return Status::ok;
}

Status finishRuntime(Status reason) {
  checkpointArmed = false;
  if (globalHooks.enterSafeIdle != 0) {
    const Status idleStatus =
        globalHooks.enterSafeIdle(globalHooks.context, reason);
    if (idleStatus != Status::ok) {
      runtimeActive = false;
      return idleStatus;
    }
  }
  runtimeActive = false;
  return reason;
}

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
  if (runtimeActive || hooks.shouldRun == 0 || hooks.yieldToVexos == 0 ||
      ((hooks.nowMilliseconds == 0) != (hooks.enterSafeIdle == 0))) {
    return Status::invalid_argument;
  }
  globalHooks = hooks;
  hooksConfigured = true;
  return Status::ok;
}

Status runtimeCheckpoint() {
  if (!runtimeActive || !checkpointArmed) {
    return Status::not_configured;
  }
  const Status checkpointStatus = checkCheckpointLimit();
  if (checkpointStatus != Status::ok) {
    checkpointFailure = checkpointStatus;
    return checkpointStatus;
  }
  const Status yieldStatus =
      globalHooks.yieldToVexos(
          globalHooks.context, config::kRuntimePeriodMilliseconds);
  if (yieldStatus != Status::ok) {
    checkpointFailure = yieldStatus;
    return yieldStatus;
  }
  checkpointTime = globalHooks.nowMilliseconds(globalHooks.context);
  return Status::ok;
}

Status runBackgroundLoop() {
  if (!hooksConfigured) {
    return Status::not_configured;
  }
  if (runtimeActive) {
    return Status::invalid_argument;
  }
  runtimeActive = true;
  checkpointArmed = globalHooks.nowMilliseconds != 0;
  checkpointFailure = Status::ok;
  for (;;) {
    if (checkpointArmed) {
      checkpointTime = globalHooks.nowMilliseconds(globalHooks.context);
    }
    const bool shouldRun = globalHooks.shouldRun(globalHooks.context);
    if (checkpointArmed) {
      const Status checkpointStatus = checkCheckpointLimit();
      if (checkpointStatus != Status::ok) {
        return finishRuntime(checkpointStatus);
      }
    }
    if (!shouldRun) {
      return finishRuntime(Status::ok);
    }
    if (checkpointArmed) {
      checkpointTime = globalHooks.nowMilliseconds(globalHooks.context);
    }
    const Status updateStatus =
        globalScheduler.runOnce(config::kRuntimePeriodSeconds);
    if (updateStatus != Status::ok) {
      return finishRuntime(updateStatus);
    }
    if (checkpointFailure != Status::ok) {
      return finishRuntime(checkpointFailure);
    }
    if (checkpointArmed) {
      const Status checkpointStatus = checkCheckpointLimit();
      if (checkpointStatus != Status::ok) {
        return finishRuntime(checkpointStatus);
      }
    }
    const Status yieldStatus =
        globalHooks.yieldToVexos(
            globalHooks.context, config::kRuntimePeriodMilliseconds);
    if (yieldStatus != Status::ok) {
      return finishRuntime(yieldStatus);
    }
    if (checkpointArmed) {
      checkpointTime = globalHooks.nowMilliseconds(globalHooks.context);
    }
  }
}

}
