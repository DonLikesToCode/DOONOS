#include "doonos/input.hpp"

namespace doonos {

Trigger::Trigger(const BooleanInput& input, float debounceSeconds)
    : input_(input),
      left_(0),
      right_(0),
      onTrue_(0),
      onFalse_(0),
      toggleOnTrue_(0),
      onTrueContext_(0),
      onFalseContext_(0),
      toggleContext_(0),
      debouncer_(debounceSeconds),
      allOf_(false),
      composite_(false),
      active_(false),
      registrationStatus_(scheduler().registerTask(this)) {}

Trigger::~Trigger() {
  scheduler().unregisterTask(this);
}

Status Trigger::setAllOf(Trigger& left, Trigger& right) {
  if (&left == this || &right == this) {
    return Status::invalid_argument;
  }
  left_ = &left;
  right_ = &right;
  allOf_ = true;
  composite_ = true;
  return Status::ok;
}

Status Trigger::setAnyOf(Trigger& left, Trigger& right) {
  if (&left == this || &right == this) {
    return Status::invalid_argument;
  }
  left_ = &left;
  right_ = &right;
  allOf_ = false;
  composite_ = true;
  return Status::ok;
}

Status Trigger::onTrue(TriggerAction action, void* context) {
  if (action == 0) {
    return Status::invalid_argument;
  }
  onTrue_ = action;
  onTrueContext_ = context;
  return Status::ok;
}

Status Trigger::onFalse(TriggerAction action, void* context) {
  if (action == 0) {
    return Status::invalid_argument;
  }
  onFalse_ = action;
  onFalseContext_ = context;
  return Status::ok;
}

Status Trigger::toggleOnTrue(TriggerAction action, void* context) {
  if (action == 0) {
    return Status::invalid_argument;
  }
  toggleOnTrue_ = action;
  toggleContext_ = context;
  return Status::ok;
}

bool Trigger::active() const {
  return active_;
}

Status Trigger::periodicUpdate(float dt) {
  if (registrationStatus_ != Status::ok) {
    return registrationStatus_;
  }
  bool raw = false;
  const Status sampleStatus = sample(&raw);
  if (sampleStatus != Status::ok) {
    return sampleStatus;
  }
  bool filtered = false;
  const Status debounceStatus = debouncer_.calculate(raw, dt, &filtered);
  if (debounceStatus != Status::ok) {
    return debounceStatus;
  }
  if (filtered == active_) {
    return Status::ok;
  }

  active_ = filtered;
  TriggerAction action = active_ ? onTrue_ : onFalse_;
  void* context = active_ ? onTrueContext_ : onFalseContext_;
  if (action != 0) {
    const Status actionStatus = action(context);
    if (actionStatus != Status::ok) {
      return actionStatus;
    }
  }
  if (active_ && toggleOnTrue_ != 0) {
    return toggleOnTrue_(toggleContext_);
  }
  return Status::ok;
}

Status Trigger::sample(bool* value) const {
  if (value == 0) {
    return Status::invalid_argument;
  }
  if (composite_) {
    if (left_ == 0 || right_ == 0) {
      return Status::invalid_argument;
    }
    *value = allOf_ ? left_->active() && right_->active()
                    : left_->active() || right_->active();
    return Status::ok;
  }
  if (input_.read == 0) {
    return Status::not_configured;
  }
  return input_.read(input_.context, value);
}

}
