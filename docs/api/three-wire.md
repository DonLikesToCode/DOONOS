# 3-wire devices and triggers

## BooleanInput

```cpp
namespace doonos {

struct BooleanInput {
  void* context;
  Status (*read)(void* context, bool* value);
};

using TriggerAction = Status (*)(void* context);

}
```

The context and read callback form a generic boolean source. Several triggers
and solenoids accept this structure.

## ThreeWireIO

```cpp
namespace doonos {
namespace hardware {

struct ThreeWireIO {
  void* context;
  Status (*readDigital)(void* context, char port, bool* value);
  Status (*writeDigital)(void* context, char port, bool value);
  Status (*readAnalog)(void* context, char port, int32_t* value);
  Status (*readEncoder)(void* context, char portA, char portB,
                        int32_t* counts);
};

Status installThreeWireIO(const ThreeWireIO* io);

}
}
```

`installThreeWireIO` requires a non-null table. It does not require each
callback to be non-null; operations fail with `Status::not_configured` when
their callback is missing.

Only ports A through H are valid. Analog and encoder ports use those same
letters.

## DigitalInput

```cpp
class DigitalInput {
 public:
  explicit DigitalInput(char port);
  Status read(bool* value) const;
};
```

```cpp compile
DigitalInput input('B');
bool value = false;
Status status = input.read(&value);
```

## DigitalOutput

```cpp
class DigitalOutput {
 public:
  explicit DigitalOutput(char port);
  Status set(bool value);
  bool value() const;
};
```

The constructor initializes logical value to false. `value` reports the last
successful backend write, not a hardware read.

## AnalogInput

```cpp
class AnalogInput {
 public:
  explicit AnalogInput(char port);
  Status read(int32_t* value) const;
};
```

## LimitSwitch

```cpp
class LimitSwitch {
 public:
  explicit LimitSwitch(char port, bool normallyClosed = false);
  Status pressed(bool* value) const;
};
```

Normally open is the default. Normally closed mode negates the raw digital
input.

```cpp compile
LimitSwitch limit('B', false);
bool pressed = false;
Status status = limit.pressed(&pressed);
```

## QuadratureEncoder

```cpp
class QuadratureEncoder {
 public:
  QuadratureEncoder(char portA, char portB);
  Status counts(int32_t* value) const;
};
```

Port A and port B must be valid and distinct.

## Solenoid

```cpp
class Solenoid : public PeriodicTask {
 public:
  explicit Solenoid(char port, float debounceSeconds = 0.02f);
  ~Solenoid() override;

  Status set(bool extended);
  Status toggle();
  Status bindToggle(const BooleanInput& input);
  Status extended(bool* value) const;
  Status periodicUpdate(float dt) override;
};

using Piston = Solenoid;
```

`set` writes logical extended state through `ThreeWireIO.writeDigital`.
`toggle` toggles the last successfully written state.
`extended` reports `Status::not_configured` until a successful write.
`bindToggle` requires a non-null BooleanInput read callback and automatically
toggles on a debounced rising edge.

```cpp compile
Solenoid piston('A', 0.020f);
piston.bindToggle(primary.a.input());
piston.set(true);
piston.toggle();
```

`Piston` is only a type alias for `Solenoid`. It is not a CTE pneumatic API or
a validated solenoid/air-valve driver.

## Trigger

```cpp
namespace doonos {

class Trigger : public PeriodicTask {
 public:
  explicit Trigger(const BooleanInput& input, float debounceSeconds = 0.0f);
  ~Trigger() override;

  Status setAllOf(Trigger& left, Trigger& right);
  Status setAnyOf(Trigger& left, Trigger& right);
  Status onTrue(TriggerAction action, void* context);
  Status onFalse(TriggerAction action, void* context);
  Status toggleOnTrue(TriggerAction action, void* context);
  bool active() const;
  Status periodicUpdate(float dt) override;
};

}
```

Constructing a trigger accepts a BooleanInput source. The source read callback
may be null and then produces `Status::not_configured` during updates.

`setAllOf` and `setAnyOf` turn this trigger into a composite. Composite triggers
read the current `active()` values of two child triggers. A trigger cannot
combine itself with one of its children.

`onTrue` and `onFalse` run once on the debounced state transition. `toggleOnTrue`
also runs on a true transition after `onTrue`. Passing a null action rejects the
request.

```cpp compile
Trigger rising(primary.a.input(), 0.020f);
rising.onTrue(toggleSolenoid, &piston);
rising.onFalse(clearIndicator, &state);

Trigger both(primary.a.input(), 0.020f);
both.setAllOf(leftBumper, rightBumper);
both.toggleOnTrue(toggleSolenoid, &piston);
```
