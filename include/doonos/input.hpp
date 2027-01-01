#pragma once

#include "doonos/pid.hpp"
#include "doonos/runtime.hpp"

namespace doonos {

struct BooleanInput {
  void* context;
  Status (*read)(void* context, bool* value);
};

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

 private:
  Status sample(bool* value) const;

  BooleanInput input_;
  Trigger* left_;
  Trigger* right_;
  TriggerAction onTrue_;
  TriggerAction onFalse_;
  TriggerAction toggleOnTrue_;
  void* onTrueContext_;
  void* onFalseContext_;
  void* toggleContext_;
  control::Debouncer debouncer_;
  bool allOf_;
  bool composite_;
  bool active_;
  Status registrationStatus_;
};

}
