# smart sensors, controllers, and radio

## SensorKind and SensorProperty

```cpp
namespace doonos {
namespace hardware {

enum class SensorKind : uint8_t {
  inertial,
  rotation,
  optical,
  distance,
  gps,
  vision
};

enum class SensorProperty : uint8_t {
  heading,
  rotation,
  acceleration,
  position,
  velocity,
  hue,
  proximity,
  distance,
  x,
  y,
  object_count,
  object_x,
  object_y
};

}
}
```

## SensorIO

```cpp
struct SensorIO {
  void* context;
  Status (*read)(void* context, int8_t port, SensorKind kind,
                 SensorProperty property, uint8_t objectIndex, float* value);
  Status (*calibrate)(void* context, int8_t port, SensorKind kind);
};

Status installSensorIO(const SensorIO* io);
```

Installation requires a non-null table and read callback. Calibration returns
`Status::unsupported` if `calibrate` is null.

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
};
```

Smart ports must be 1 through 21. `read` on the primary property returns the
filtered cache when filtering is enabled and a cached value exists. Other
properties read directly through the callback.

- `zero`: uses the current raw primary value and sets offset to its negation.
- `setOffset`: finite offset.
- `setInverted`: negates transformed primary values.
- `setContinuousInput`: enables wrapped range handling with minimum less than
  maximum.
- `setFilterAlpha`: finite 0 through 1; periodic updates use exponential
  smoothing.
- `calibrate`: delegates to SensorIO calibration.
- `periodicUpdate`: validates `dt` and refreshes the primary-property filter.

For primary properties, `transform` applies offset, inversion, and continuous
wrap in that order.

## sensor classes

```cpp
class InertialSensor : public SmartSensor {
 public:
  explicit InertialSensor(int8_t port);
  Status heading(float* degrees);
  Status rotation(float* degrees);
  Status acceleration(float* value);
};

class RotationSensor : public SmartSensor {
 public:
  explicit RotationSensor(int8_t port);
  Status position(float* degrees);
  Status velocity(float* degreesPerSecond);
};

class OpticalSensor : public SmartSensor {
 public:
  explicit OpticalSensor(int8_t port);
  Status hue(float* degrees);
  Status proximity(float* percent);
};

class DistanceSensor : public SmartSensor {
 public:
  explicit DistanceSensor(int8_t port);
  Status millimeters(float* value);
};

class GPSSensor : public SmartSensor {
 public:
  explicit GPSSensor(int8_t port);
  Status x(float* millimeters);
  Status y(float* millimeters);
  Status heading(float* degrees);
};

class VisionSensor : public SmartSensor {
 public:
  explicit VisionSensor(int8_t port);
  Status objectCount(float* count);
  Status objectX(uint8_t index, float* center);
  Status objectY(uint8_t index, float* center);
};
```

Primary properties are heading for inertial/GPS, position for rotation, hue for
optical, distance for distance, and object count for vision.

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

Sensor reads reject null output pointers and non-finite raw values. Non-finite
raw values produce `Status::device_error`.

## controller

```cpp
enum class ControllerAxis : uint8_t {
  left_x,
  left_y,
  right_x,
  right_y
};

enum class ControllerButtonId : uint8_t {
  a,
  b,
  x,
  y,
  l1,
  l2,
  r1,
  r2,
  up,
  down,
  left,
  right
};

struct ControllerIO {
  void* context;
  Status (*readAxis)(void* context, uint8_t controller,
                     ControllerAxis axis, float* value);
  Status (*readButton)(void* context, uint8_t controller,
                       ControllerButtonId button, bool* value);
  Status (*rumble)(void* context, uint8_t controller, const char* pattern);
  Status (*connected)(void* context, uint8_t controller, bool* value);
};

Status installControllerIO(const ControllerIO* io);
```

Installation requires a non-null table plus axis and button callbacks. Rumble
and connected operations require their callbacks and otherwise return
`Status::not_configured`.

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

  ControllerButton a;
  ControllerButton b;
  ControllerButton x;
  ControllerButton y;
  ControllerButton l1;
  ControllerButton l2;
  ControllerButton r1;
  ControllerButton r2;
  ControllerButton up;
  ControllerButton down;
  ControllerButton left;
  ControllerButton right;
};
```

Controller IDs are 1 or 2. Invalid IDs reject axis, rumble, and connection
calls. `ControllerButton.pressed` also rejects a null controller or output.
`input` returns a callback object that can be used by `Trigger` or `Solenoid`.

```cpp compile
Controller primary(1);
float axis = 0.0f;
bool pressed = false;
primary.axis(ControllerAxis::left_y, &axis);
primary.a.pressed(&pressed);
primary.rumble("..");
```

## radio

```cpp
struct RadioLinkIO {
  void* context;
  Status (*connected)(void* context, bool* value);
};

Status installRadioLinkIO(const RadioLinkIO* io);

class RadioLink {
 public:
  Status connected(bool* value) const;
};
```

`installRadioLinkIO` requires a non-null table and connected callback.
`RadioLink.connected` rejects a null output and reports `Status::not_configured`
before installation.
