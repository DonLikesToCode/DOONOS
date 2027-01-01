#pragma once

#include "doonos/config.hpp"
#include "doonos/hal/three_wire.hpp"
#include "doonos/input.hpp"
#include "doonos/runtime.hpp"

#include <stdint.h>

namespace doonos {
namespace hardware {

using ThreeWireIO = hal::ThreeWireIO;

Status installThreeWireIO(const ThreeWireIO* io);

class DigitalInput {
 public:
  explicit DigitalInput(char port);
  Status read(bool* value) const;

 private:
  char port_;
};

class DigitalOutput {
 public:
  explicit DigitalOutput(char port);
  Status set(bool value);
  bool value() const;

 protected:
  char port_;
  bool value_;
};

class AnalogInput {
 public:
  explicit AnalogInput(char port);
  Status read(int32_t* value) const;

 private:
  char port_;
};

class LimitSwitch {
 public:
  explicit LimitSwitch(char port, bool normallyClosed = false);
  Status pressed(bool* value) const;

 private:
  DigitalInput input_;
  bool normallyClosed_;
};

class QuadratureEncoder {
 public:
  QuadratureEncoder(char portA, char portB);
  Status counts(int32_t* value) const;

 private:
  char portA_;
  char portB_;
};

class Solenoid : public PeriodicTask {
 public:
  explicit Solenoid(char port,
                    float debounceSeconds =
                        config::kDefaultSolenoidDebounceSeconds);
  ~Solenoid() override;

  Status set(bool extended);
  Status toggle();
  Status bindToggle(const BooleanInput& input);
  Status extended(bool* value) const;
  Status periodicUpdate(float dt) override;

 private:
  char port_;
  bool extended_;
  bool stateKnown_;
  bool previousButton_;
  bool buttonBound_;
  BooleanInput button_;
  control::Debouncer debouncer_;
  Status registrationStatus_;
};

using Piston = Solenoid;

}
}
