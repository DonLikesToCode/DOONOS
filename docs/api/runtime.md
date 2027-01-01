# runtime and scheduler

## PeriodicTask

```cpp
namespace doonos {

class PeriodicTask {
 public:
  virtual ~PeriodicTask() {}
  virtual Status periodicUpdate(float dt) = 0;
};

}
```

`periodicUpdate` receives elapsed seconds. Implementations must reject zero,
negative, or non-finite `dt` unless the specific implementation has different
documented behavior. `Motor`, `MotorGroup`, `ServoMotor`, `SmartSensor`,
`Solenoid`, and `Trigger` derive from `PeriodicTask`.

## Scheduler

```cpp
namespace doonos {

class Scheduler {
 public:
  static const uint8_t kCapacity = 64;

  Status registerTask(PeriodicTask* task);
  void unregisterTask(PeriodicTask* task);
  Status runOnce(float dt);
};

Scheduler& scheduler();

}
```

### registerTask

Registers a task once. A repeated pointer returns `Status::ok`. A new task
after 64 registered tasks returns `Status::capacity_exceeded`.

### unregisterTask

Removes a registered task. It is safe to call with an unregistered pointer.

### runOnce

Calls every registered task with the supplied `dt`. It validates `dt` and
returns the first non-`ok` task status; it continues through the remaining task
list after a task error.

```cpp compile
doonos::Scheduler& scheduler = doonos::scheduler();
Status status = scheduler.runOnce(0.010f);
```

## runtime hooks

```cpp
namespace doonos {

struct RuntimeHooks {
  void* context;
  bool (*shouldRun)(void* context);
  Status (*yieldToVexos)(void* context, uint32_t periodMilliseconds);
};

Status configureRuntime(const RuntimeHooks& hooks);
Status runBackgroundLoop();

}
```

Both callbacks must be non-null. `configureRuntime` accepts the hook table.
`runBackgroundLoop` calls `shouldRun`, runs a 10 ms scheduler update, then calls
`yieldToVexos(..., 10)`, repeating until `shouldRun` becomes false or an update
or yield returns an error.

```cpp
struct RuntimeState {
  bool running;
};

bool shouldRun(void* context) {
  RuntimeState* state = static_cast<RuntimeState*>(context);
  return state->running;
}

Status yieldToVexos(void* context, uint32_t periodMilliseconds) {
  (void)context;
  if (periodMilliseconds != 10) {
    return Status::invalid_argument;
  }
  return Status::ok;
}

RuntimeState state = {true};
RuntimeHooks hooks = {&state, shouldRun, yieldToVexos};
Status status = configureRuntime(hooks);
```

This is a cooperative loop, not a hardware timer or VEXos task implementation.
The supplied yield callback owns all real-time and firmware behavior.
