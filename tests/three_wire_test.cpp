#include "doonos/three_wire.hpp"

#define CHECK(value)               \
  do {                             \
    if (!(value)) return __LINE__; \
  } while (false)

namespace {

struct State {
  bool digital[8];
  bool outputs[8];
  int32_t analog[8];
  int32_t encoder;
  uint8_t actions;
};

uint8_t portIndex(char port) {
  return static_cast<uint8_t>(port - 'A');
}

doonos::Status readDigital(void* context, char port, bool* value) {
  State* state = static_cast<State*>(context);
  *value = state->digital[portIndex(port)];
  return doonos::Status::ok;
}

doonos::Status writeDigital(void* context, char port, bool value) {
  State* state = static_cast<State*>(context);
  state->outputs[portIndex(port)] = value;
  return doonos::Status::ok;
}

doonos::Status readAnalog(void* context, char port, int32_t* value) {
  State* state = static_cast<State*>(context);
  *value = state->analog[portIndex(port)];
  return doonos::Status::ok;
}

doonos::Status readEncoder(void* context, char, char, int32_t* value) {
  State* state = static_cast<State*>(context);
  *value = state->encoder;
  return doonos::Status::ok;
}

doonos::Status readButton(void* context, bool* value) {
  State* state = static_cast<State*>(context);
  *value = state->digital[0];
  return doonos::Status::ok;
}

doonos::Status action(void* context) {
  State* state = static_cast<State*>(context);
  ++state->actions;
  return doonos::Status::ok;
}

}

int main() {
  using namespace doonos;
  using namespace doonos::hardware;

  State state = {};
  state.digital[1] = true;
  state.analog[2] = 512;
  state.encoder = 1234;
  ThreeWireIO io = {&state, readDigital, writeDigital, readAnalog,
                    readEncoder};
  CHECK(installThreeWireIO(&io) == Status::ok);

  DigitalInput digital('B');
  bool value = false;
  CHECK(digital.read(&value) == Status::ok);
  CHECK(value);
  CHECK(digital.read(0) == Status::invalid_argument);
  CHECK(DigitalInput('Z').read(&value) == Status::invalid_argument);
  CHECK(DigitalOutput('A').set(true) == Status::ok);
  CHECK(DigitalOutput('I').set(true) == Status::invalid_argument);

  AnalogInput analog('C');
  int32_t analogValue = 0;
  CHECK(analog.read(&analogValue) == Status::ok);
  CHECK(analogValue == 512);

  LimitSwitch normallyClosed('B', true);
  CHECK(normallyClosed.pressed(&value) == Status::ok);
  CHECK(!value);

  QuadratureEncoder encoder('D', 'E');
  int32_t counts = 0;
  CHECK(encoder.counts(&counts) == Status::ok);
  CHECK(counts == 1234);
  CHECK(QuadratureEncoder('D', 'D').counts(&counts) ==
        Status::invalid_argument);

  const BooleanInput button = {&state, readButton};
  Solenoid solenoid('A', 0.02f);
  CHECK(solenoid.extended(&value) == Status::not_configured);
  CHECK(solenoid.bindToggle(button) == Status::ok);
  state.digital[0] = true;
  CHECK(scheduler().runOnce(0.01f) == Status::ok);
  CHECK(scheduler().runOnce(0.01f) == Status::ok);
  CHECK(state.outputs[0]);
  CHECK(solenoid.extended(&value) == Status::ok);
  CHECK(value);

  Trigger rising(button, 0.02f);
  CHECK(rising.onTrue(action, &state) == Status::ok);
  CHECK(scheduler().runOnce(0.01f) == Status::ok);
  CHECK(scheduler().runOnce(0.01f) == Status::ok);
  CHECK(state.actions == 1);
  return 0;
}
