# Runtime and scheduler

## PeriodicTask

```cpp
class PeriodicTask {
 public:
  virtual ~PeriodicTask();
  virtual Status periodicUpdate(float dt) = 0;
};
```

`dt` is elapsed time in seconds. Motors, motor groups, servos, smart sensors,
solenoids, triggers, and telemetry protocols use periodic updates.

## Scheduler

```cpp
class Scheduler {
 public:
  static const uint8_t kCapacity = 64;

  Status registerTask(PeriodicTask* task);
  void unregisterTask(PeriodicTask* task);
  Status runOnce(float dt);
};

Scheduler& scheduler();
```

`registerTask` stores each task once, rejects null pointers, and returns
`Status::capacity_exceeded` when all 64 slots are in use. `unregisterTask`
removes a task if present. `runOnce(dt)` calls every registered task with the
same interval and returns the first error after finishing the update pass.

```cpp compile
doonos::Scheduler& tasks = doonos::scheduler();
doonos::Status status = tasks.runOnce(0.010f);
```

## RuntimeHooks

```cpp
struct RuntimeHooks {
  void* context;
  bool (*shouldRun)(void* context);
  Status (*yieldToVexos)(void* context, uint32_t periodMilliseconds);
  uint32_t (*nowMilliseconds)(void* context);
  Status (*enterSafeIdle)(void* context, Status reason);

  RuntimeHooks(void* context = 0,
               bool (*shouldRun)(void*) = 0,
               Status (*yieldToVexos)(void*, uint32_t) = 0,
               uint32_t (*nowMilliseconds)(void*) = 0,
               Status (*enterSafeIdle)(void*, Status) = 0);
};

Status configureRuntime(const RuntimeHooks& hooks);
Status runtimeCheckpoint();
Status runBackgroundLoop();
```

`shouldRun` and `yieldToVexos` are required. The clock and safe-idle callbacks
are optional but must be supplied together. The convenience constructor also
accepts only the first three fields.

`runBackgroundLoop` checks `shouldRun`, runs the scheduler with `dt = 0.010f`,
and calls `yieldToVexos(context, 10)` on each pass. It exits when `shouldRun`
returns false or when an update or yield returns an error. If configured,
`enterSafeIdle` receives the exit status.

```cpp
struct RuntimeState {
  bool running;
  uint32_t now;
};

bool shouldRun(void* context);
Status yieldToVexos(void* context, uint32_t milliseconds);
uint32_t nowMilliseconds(void* context);
Status enterSafeIdle(void* context, Status reason);

RuntimeState state = {true, 0};
RuntimeHooks hooks(&state, shouldRun, yieldToVexos, nowMilliseconds,
                   enterSafeIdle);
Status status = configureRuntime(hooks);
```

The optional clock enables a 50 ms checkpoint limit. A scheduler update that
exceeds the limit exits through `enterSafeIdle` with `Status::device_error`.
Call `runtimeCheckpoint()` from long-running cooperative work to yield through
the configured callback and check the elapsed interval.

The limit is checked at cooperative checkpoints and after scheduler tasks
return. Keep periodic tasks bounded, and call `runtimeCheckpoint()` from
long-running loops.
