#pragma once

#include "doonos/input.hpp"
#include "doonos/runtime.hpp"

#include <stdint.h>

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
  explicit Solenoid(char port, float debounceSeconds = 0.02f);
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
