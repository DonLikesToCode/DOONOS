#include "doonos/sensors.hpp"
#include "doonos/three_wire.hpp"

#define CHECK(value)               \
  do {                             \
    if (!(value)) return __LINE__; \
  } while (false)

namespace {

struct State {
  float heading;
  float axis;
  bool button;
  bool controllerConnected;
  bool radioConnected;
  uint8_t rumbleCount;
  uint8_t sensorReadCount;
  uint8_t calibrationCount;
};

doonos::Status readSensor(void* context, int8_t, doonos::hardware::SensorKind,
                          doonos::hardware::SensorProperty property, uint8_t,
                          float* value) {
  State* state = static_cast<State*>(context);
  ++state->sensorReadCount;
  if (property == doonos::hardware::SensorProperty::heading) {
    *value = state->heading;
    return doonos::Status::ok;
  }
  *value = 42.0f;
  return doonos::Status::ok;
}

doonos::Status calibrateSensor(void* context, int8_t,
                               doonos::hardware::SensorKind) {
  State* state = static_cast<State*>(context);
  ++state->calibrationCount;
  return doonos::Status::ok;
}

doonos::Status readAxis(void* context, uint8_t,
                        doonos::hardware::ControllerAxis, float* value) {
  State* state = static_cast<State*>(context);
  *value = state->axis;
  return doonos::Status::ok;
}

doonos::Status readButton(void* context, uint8_t,
                          doonos::hardware::ControllerButtonId, bool* value) {
  State* state = static_cast<State*>(context);
  *value = state->button;
  return doonos::Status::ok;
}

doonos::Status rumble(void* context, uint8_t, const char*) {
  State* state = static_cast<State*>(context);
  ++state->rumbleCount;
  return doonos::Status::ok;
}

doonos::Status controllerConnected(void* context, uint8_t, bool* value) {
  State* state = static_cast<State*>(context);
  *value = state->controllerConnected;
  return doonos::Status::ok;
}

doonos::Status radioConnected(void* context, bool* value) {
  State* state = static_cast<State*>(context);
  *value = state->radioConnected;
  return doonos::Status::ok;
}

class CustomFilterSensor : public doonos::hardware::InertialSensor {
 public:
  explicit CustomFilterSensor(int8_t port) : InertialSensor(port) {}

 protected:
  doonos::Status filterValue(float previous, float input, float,
                             float* filtered) const override {
    if (filtered == 0) {
      return doonos::Status::invalid_argument;
    }
    *filtered = (previous + input) * 0.5f;
    return doonos::Status::ok;
  }
};

}

int main() {
  using namespace doonos;
  using namespace doonos::hardware;

  State state = {359.0f, -25.0f, true, true, false, 0, 0, 0};
  SensorIO sensors = {&state, readSensor, calibrateSensor};
  ControllerIO controllers = {&state, readAxis, readButton, rumble,
                              controllerConnected};
  RadioLinkIO radio = {&state, radioConnected};
  CHECK(installSensorIO(&sensors) == Status::ok);
  CHECK(installControllerIO(&controllers) == Status::ok);
  CHECK(installRadioLinkIO(&radio) == Status::ok);

  {
    InertialSensor invalid(22);
    const uint8_t readsBefore = state.sensorReadCount;
    const uint8_t calibrationsBefore = state.calibrationCount;
    CHECK(invalid.heading(0) == Status::invalid_argument);
    CHECK(invalid.zero() == Status::invalid_argument);
    CHECK(invalid.calibrate() == Status::invalid_argument);
    CHECK(state.sensorReadCount == readsBefore);
    CHECK(state.calibrationCount == calibrationsBefore);
  }

  {
    InertialSensor inertial(8);
    CHECK(inertial.setContinuousInput(0.0f, 360.0f) == Status::ok);
    CHECK(inertial.setFilterAlpha(0.5f) == Status::ok);
    CHECK(inertial.setOffset(__builtin_inff()) == Status::invalid_argument);
    float heading = 0.0f;
    CHECK(inertial.heading(&heading) == Status::ok);
    CHECK(heading == -1.0f);
    CHECK(scheduler().runOnce(0.01f) == Status::ok);
    state.heading = 20.0f;
    CHECK(scheduler().runOnce(0.01f) == Status::ok);
    CHECK(inertial.heading(&heading) == Status::ok);
    CHECK(heading == 9.5f);
  }

  {
    CustomFilterSensor sensor(9);
    CHECK(sensor.setFilterAlpha(0.25f) == Status::ok);
    state.heading = 20.0f;
    CHECK(scheduler().runOnce(0.01f) == Status::ok);
    state.heading = 40.0f;
    CHECK(scheduler().runOnce(0.01f) == Status::ok);
    float heading = 0.0f;
    CHECK(sensor.heading(&heading) == Status::ok);
    CHECK(heading == 30.0f);
  }

  Controller controller(1);
  float axis = 0.0f;
  bool pressed = false;
  bool connected = false;
  CHECK(controller.axis(ControllerAxis::left_y, &axis) == Status::ok);
  CHECK(axis == -25.0f);
  CHECK(controller.a.pressed(&pressed) == Status::ok);
  CHECK(pressed);
  CHECK(controller.connected(&connected) == Status::ok);
  CHECK(connected);
  CHECK(controller.rumble("..") == Status::ok);
  CHECK(state.rumbleCount == 1);

  RadioLink radioLink;
  CHECK(radioLink.connected(&connected) == Status::ok);
  CHECK(!connected);
  return 0;
}
