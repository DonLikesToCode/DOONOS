# Smart sensors and peripherals

## Sensor backend

```cpp
enum class SensorKind : uint8_t {
  inertial, rotation, optical, distance, gps, vision
};

enum class SensorProperty : uint8_t {
  heading, rotation, acceleration, position, velocity, hue, proximity,
  distance, x, y, object_count, object_x, object_y
};

struct SensorIO {
  void* context;
  Status (*read)(void*, int8_t port, SensorKind, SensorProperty,
                 uint8_t objectIndex, float* value);
  Status (*calibrate)(void*, int8_t port, SensorKind);
};

Status installSensorIO(const SensorIO* io);
```

Smart ports range from 1 through 21. Install a table with a read callback
before using a sensor. Calibration uses the optional `calibrate` callback.

## SmartSensor

```cpp
class SmartSensor : public PeriodicTask {
 public:
  SmartSensor(int8_t port, SensorKind kind, SensorProperty primaryProperty);
  ~SmartSensor() override;

  Status read(SensorProperty property, float* value,
              uint8_t objectIndex = 0);
  Status zero();
  Status setOffset(float offset);
  Status setInverted(bool inverted);
  Status setContinuousInput(float minimum, float maximum);
  Status disableContinuousInput();
  Status setFilterAlpha(float alpha);
  Status calibrate();
  Status periodicUpdate(float dt) override;

 protected:
  virtual Status filterValue(float previous, float input, float alpha,
                             float* filtered) const;
};
```

Configuration applies to the primary property unless a read method specifies
another property:

- `zero` reads the primary value and sets the offset to its negative.
- `setOffset` sets a finite additive offset.
- `setInverted` enables or disables sign inversion.
- `setContinuousInput` uses the difference between its arguments as the period
  and wraps around the first argument. For example, `(0, 360)` maps a heading
  of 359 degrees to -1 degree.
- `disableContinuousInput` disables wrapping.
- `setFilterAlpha` selects an exponential filter factor from 0 to 1.
- `calibrate` calls the installed calibration callback.
- `periodicUpdate` refreshes the filtered primary-property value.

Override `filterValue` to provide a custom primary-property filter. The
default implementation applies the configured exponential factor.

## Sensor classes

| Class | Constructor | Read methods |
| --- | --- | --- |
| `InertialSensor` | `InertialSensor(int8_t port)` | `heading`, `rotation`, `acceleration` |
| `RotationSensor` | `RotationSensor(int8_t port)` | `position`, `velocity` |
| `OpticalSensor` | `OpticalSensor(int8_t port)` | `hue`, `proximity` |
| `DistanceSensor` | `DistanceSensor(int8_t port)` | `millimeters` |
| `GPSSensor` | `GPSSensor(int8_t port)` | `x`, `y`, `heading` |
| `VisionSensor` | `VisionSensor(int8_t port)` | `objectCount`, `objectX`, `objectY` |

Each read method accepts an output pointer. Vision object coordinates also
accept an object index.

```cpp compile
InertialSensor inertial(8);
inertial.setContinuousInput(0.0f, 360.0f);
inertial.setFilterAlpha(0.25f);

float heading = 0.0f;
inertial.heading(&heading);

RotationSensor rotation(9);
float position = 0.0f;
rotation.position(&position);

DistanceSensor distance(11);
float millimeters = 0.0f;
distance.millimeters(&millimeters);
```

The primary properties are inertial/GPS heading, rotation position, optical
hue, distance, and vision object count.

## Controller

```cpp
enum class ControllerAxis : uint8_t { left_x, left_y, right_x, right_y };

enum class ControllerButtonId : uint8_t {
  a, b, x, y, l1, l2, r1, r2, up, down, left, right
};

struct ControllerIO {
  void* context;
  Status (*readAxis)(void*, uint8_t controller, ControllerAxis, float*);
  Status (*readButton)(void*, uint8_t controller, ControllerButtonId, bool*);
  Status (*rumble)(void*, uint8_t controller, const char* pattern);
  Status (*connected)(void*, uint8_t controller, bool*);
};

Status installControllerIO(const ControllerIO* io);
```

Controller IDs are 1 and 2. Axis and button callbacks are required.

```cpp
class ControllerButton {
 public:
  ControllerButton(Controller* controller, ControllerButtonId id);
  Status pressed(bool* value) const;
  BooleanInput input();
};

class Controller {
 public:
  explicit Controller(uint8_t id);
  Controller(const Controller&) = delete;
  Controller& operator=(const Controller&) = delete;

  Status axis(ControllerAxis axis, float* value) const;
  Status rumble(const char* pattern) const;
  Status connected(bool* value) const;
  uint8_t id() const;

  ControllerButton a, b, x, y, l1, l2, r1, r2;
  ControllerButton up, down, left, right;
};
```

Button members expose `pressed()` and `input()`. Use the BooleanInput returned
by `input()` with a trigger or solenoid binding.

```cpp compile
Controller primary(1);
float axis = 0.0f;
bool pressed = false;
primary.axis(ControllerAxis::left_y, &axis);
primary.a.pressed(&pressed);
primary.rumble("..");
```

## RadioLink

```cpp
struct RadioLinkIO {
  void* context;
  Status (*connected)(void*, bool* value);
};

Status installRadioLinkIO(const RadioLinkIO* io);

class RadioLink {
 public:
  Status connected(bool* value) const;
};
```

Install a `RadioLinkIO` table with its `connected` callback before querying
link state.
