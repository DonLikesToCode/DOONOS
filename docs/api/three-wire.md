# 3-wire devices and triggers

## ThreeWireIO

```cpp
struct ThreeWireIO {
  void* context;
  Status (*readDigital)(void*, char port, bool* value);
  Status (*writeDigital)(void*, char port, bool value);
  Status (*readAnalog)(void*, char port, int32_t* value);
  Status (*readEncoder)(void*, char portA, char portB, int32_t* counts);
};

Status installThreeWireIO(const ThreeWireIO* io);
```

Install the table before using ADI wrappers. Valid port labels are `A` through
`H`. Each operation returns `Status::not_configured` when its callback is
missing.

## Digital and analog I/O

```cpp
class DigitalInput {
 public:
  explicit DigitalInput(char port);
  Status read(bool* value) const;
};

class DigitalOutput {
 public:
  explicit DigitalOutput(char port);
  Status set(bool value);
  bool value() const;
};

class AnalogInput {
 public:
  explicit AnalogInput(char port);
  Status read(int32_t* value) const;
};
```

`DigitalOutput::value()` reports the last successful write. `AnalogInput`
returns the integer value supplied by its callback.

```cpp compile
DigitalInput button('B');
DigitalOutput led('C');
AnalogInput potentiometer('D');

bool pressed = false;
int32_t analogValue = 0;
button.read(&pressed);
led.set(pressed);
potentiometer.read(&analogValue);
```

## LimitSwitch

```cpp
class LimitSwitch {
 public:
  explicit LimitSwitch(char port, bool normallyClosed = false);
  Status pressed(bool* value) const;
};
```

The default is normally open. Set `normallyClosed` to `true` to invert the raw
digital input.

## QuadratureEncoder

```cpp
class QuadratureEncoder {
 public:
  QuadratureEncoder(char portA, char portB);
  Status counts(int32_t* value) const;
};
```

The two ports must be valid and distinct.

## Solenoid and Piston

```cpp
class Solenoid : public PeriodicTask {
 public:
  explicit Solenoid(
      char port,
      float debounceSeconds = config::kDefaultSolenoidDebounceSeconds);
  ~Solenoid() override;

  Status set(bool extended);
  Status toggle();
  Status bindToggle(const BooleanInput& input);
  Status extended(bool* value) const;
  Status periodicUpdate(float dt) override;
};

using Piston = Solenoid;
```

`set` writes the requested logical state. `toggle` switches the last
successfully written state. `bindToggle` subscribes to a BooleanInput and
toggles on a debounced rising edge. Solenoids register with the scheduler when
constructed.

```cpp compile
Solenoid piston('A');
piston.bindToggle(primary.a.input());
piston.set(true);
piston.toggle();
```

`Piston` is a type alias for `Solenoid`.

## Trigger

`BooleanInput` contains a context pointer and `Status (*read)(void*, bool*)`.
Actions use the `TriggerAction` type:

```cpp
using TriggerAction = Status (*)(void* context);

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
```

`setAllOf` and `setAnyOf` compose two triggers. `onTrue` and `onFalse` invoke
their callbacks on debounced state transitions. `toggleOnTrue` registers an
additional callback for the rising transition. Triggers update automatically
through the scheduler.

```cpp compile
Trigger left(primary.l1.input(), 0.02f);
Trigger right(primary.r1.input(), 0.02f);
Trigger both(BooleanInput{0, 0}, 0.02f);
both.setAllOf(left, right);
both.toggleOnTrue(toggleSolenoid, &piston);
```
