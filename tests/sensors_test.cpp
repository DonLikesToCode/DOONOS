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
};

doonos::Status readSensor(void* context, int8_t, doonos::hardware::SensorKind,
                          doonos::hardware::SensorProperty property, uint8_t,
                          float* value) {
  State* state = static_cast<State*>(context);
  if (property == doonos::hardware::SensorProperty::heading) {
    *value = state->heading;
    return doonos::Status::ok;
  }
  *value = 42.0f;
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

}

int main() {
  using namespace doonos;
  using namespace doonos::hardware;

  State state = {359.0f, -25.0f, true, true, false, 0};
  SensorIO sensors = {&state, readSensor, 0};
  ControllerIO controllers = {&state, readAxis, readButton, rumble,
                              controllerConnected};
  RadioLinkIO radio = {&state, radioConnected};
  CHECK(installSensorIO(&sensors) == Status::ok);
  CHECK(installControllerIO(&controllers) == Status::ok);
  CHECK(installRadioLinkIO(&radio) == Status::ok);

  {
    InertialSensor inertial(8);
    CHECK(inertial.setContinuousInput(0.0f, 360.0f) == Status::ok);
    CHECK(inertial.setFilterAlpha(0.5f) == Status::ok);
    float heading = 0.0f;
    CHECK(inertial.heading(&heading) == Status::ok);
    CHECK(heading == -1.0f);
    CHECK(scheduler().runOnce(0.01f) == Status::ok);
    state.heading = 20.0f;
    CHECK(scheduler().runOnce(0.01f) == Status::ok);
    CHECK(inertial.heading(&heading) == Status::ok);
    CHECK(heading == 9.5f);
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
