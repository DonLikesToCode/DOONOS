#include "doonos/motor.hpp"

#define CHECK(value)               \
  do {                             \
    if (!(value)) return __LINE__; \
  } while (false)

namespace {

struct DeviceState {
  float voltages[22];
  doonos::hardware::MotorConfiguration configurations[22];
  float position;
  uint8_t writes;
  uint8_t yields;
  uint8_t runningChecks;
};

doonos::Status configure(
    void* context, int8_t port,
    const doonos::hardware::MotorConfiguration* configuration) {
  DeviceState* state = static_cast<DeviceState*>(context);
  const int index = port < 0 ? -port : port;
  state->configurations[index] = *configuration;
  return doonos::Status::ok;
}

doonos::Status writeVoltage(void* context, int8_t port, float millivolts) {
  DeviceState* state = static_cast<DeviceState*>(context);
  const int index = port < 0 ? -port : port;
  state->voltages[index] = millivolts;
  ++state->writes;
  return doonos::Status::ok;
}

doonos::Status readPosition(void* context, int8_t, float* degrees) {
  DeviceState* state = static_cast<DeviceState*>(context);
  *degrees = state->position;
  return doonos::Status::ok;
}

bool shouldRun(void* context) {
  DeviceState* state = static_cast<DeviceState*>(context);
  return state->runningChecks++ == 0;
}

doonos::Status yieldToVexos(void* context, uint32_t periodMilliseconds) {
  DeviceState* state = static_cast<DeviceState*>(context);
  if (periodMilliseconds != 10) {
    return doonos::Status::invalid_argument;
  }
  ++state->yields;
  return doonos::Status::ok;
}

class FeedforwardMotor : public doonos::hardware::Motor {
 public:
  FeedforwardMotor(int8_t port, const doonos::hardware::MotorConfig& config)
      : Motor(port, config) {}

 protected:
  doonos::Status processVoltage(float requested, float dt,
                                float* output) const override {
    if (output == 0 || dt <= 0.0f) {
      return doonos::Status::invalid_argument;
    }
    *output = requested + 250.0f;
    return doonos::Status::ok;
  }
};

}

int main() {
  using namespace doonos;
  using namespace doonos::hardware;

  DeviceState state = {};
  MotorIO io = {&state, configure, writeVoltage, readPosition};
  CHECK(installMotorIO(&io) == Status::ok);

  {
    MotorConfig invalidConfig;
    invalidConfig.deadbandMillivolts = -1.0f;
    Motor invalidConfigured(9, invalidConfig);
    CHECK(invalidConfigured.setVoltage(100.0f) == Status::invalid_argument);
    Motor invalidPort(22, Gearset::green, MotorType::standard_11w);
    CHECK(invalidPort.setVoltage(100.0f) == Status::invalid_argument);
  }

  {
    ServoConfig invalidConfig;
    invalidConfig.softLimitsEnabled = true;
    invalidConfig.minimumDegrees = 10.0f;
    invalidConfig.maximumDegrees = 10.0f;
    ServoMotor servo(9, invalidConfig);
    CHECK(servo.setTargetPosition(12.0f) == Status::invalid_argument);
    CHECK(servo.periodicUpdate(0.01f) == Status::invalid_argument);
  }

  {
    Motor leader(2, Gearset::green, MotorType::standard_11w);
    Motor follower(-3, Gearset::green, MotorType::standard_11w);
    MotorGroup drive;
    CHECK(drive.add(leader) == Status::ok);
    CHECK(follower.follow(leader, true) == Status::ok);
    CHECK(drive.setVoltage(5000.0f) == Status::ok);
    CHECK(scheduler().runOnce(0.01f) == Status::ok);
    CHECK(state.voltages[2] == 5000.0f);
    CHECK(state.voltages[3] == -5000.0f);
    CHECK(state.writes == 2);
    CHECK(leader.setVoltage(20000.0f) == Status::ok);
    CHECK(leader.commandedVoltage() == config::kMaximumMotorVoltageMillivolts);
    CHECK(leader.setVoltage(__builtin_inff()) == Status::invalid_argument);
  }

  {
    const control::Gains gains = {10.0f, 0.0f, 0.0f, 0.0f,
                                  0.0f, 0.0f, 0.0f, 1.0f};
    ServoMotor servo(4, Gearset::red, MotorType::standard_5_5w, gains);
    CHECK(servo.setSoftLimits(0.0f, 90.0f) == Status::ok);
    CHECK(servo.setMoveRate(100.0f) == Status::ok);
    CHECK(servo.setTargetPosition(30.0f) == Status::ok);
    CHECK(scheduler().runOnce(0.1f) == Status::ok);
    CHECK(state.voltages[4] == 101.0f);
    CHECK(servo.setTargetPosition(100.0f) == Status::invalid_argument);
  }

  {
    MotorConfig defaults;
    CHECK(defaults.currentLimitMilliamps ==
          config::kDefaultMotorCurrentLimitMilliamps);
    CHECK(defaults.voltageCompensationMillivolts ==
          config::kDefaultMotorVoltageCompensationMillivolts);

    MotorConfig motorConfig(Gearset::red, MotorType::standard_5_5w);
    motorConfig.currentLimitMilliamps = 1200.0f;
    motorConfig.voltageCompensationMillivolts = 9000.0f;
    motorConfig.deadbandMillivolts = 100.0f;
    motorConfig.slewRateMillivoltsPerSecond = 5000.0f;
    FeedforwardMotor motor(7, motorConfig);
    CHECK(motor.setVoltage(200.0f) == Status::ok);
    CHECK(scheduler().runOnce(0.1f) == Status::ok);
    CHECK(state.configurations[7].gearset == Gearset::red);
    CHECK(state.configurations[7].type == MotorType::standard_5_5w);
    CHECK(state.configurations[7].currentLimitMilliamps == 1200.0f);
    CHECK(state.configurations[7].voltageCompensationMillivolts == 9000.0f);
    CHECK(state.voltages[7] == 450.0f);
  }

  {
    const control::Gains gains = {1.0f, 0.0f, 0.0f, 0.0f,
                                  0.0f, 0.0f, 0.0f, 0.0f};
    ServoConfig configuration(MotorConfig(Gearset::blue,
                                          MotorType::standard_11w),
                              control::PidConfig(gains));
    configuration.softLimitsEnabled = true;
    configuration.minimumDegrees = 0.0f;
    configuration.maximumDegrees = 45.0f;
    configuration.moveRateDegreesPerSecond = 30.0f;
    ServoMotor servo(8, configuration);
    CHECK(servo.setTargetPosition(45.0f) == Status::ok);
    CHECK(servo.setTargetPosition(46.0f) == Status::invalid_argument);
    CHECK(scheduler().runOnce(0.1f) == Status::ok);
    CHECK(state.voltages[8] == 3.0f);
  }

  {
    const control::Gains gains = {2.0f, 0.0f, 0.0f, 0.0f,
                                  0.0f, 0.0f, 0.0f, 0.0f};
    ServoMotor leader(5, Gearset::blue, MotorType::standard_11w, gains);
    ServoMotor follower(6, Gearset::blue, MotorType::standard_11w, gains);
    CHECK(leader.setTargetPosition(20.0f) == Status::ok);
    CHECK(follower.follow(leader, false, FollowMode::setpoint) == Status::ok);
    CHECK(scheduler().runOnce(0.01f) == Status::ok);
    CHECK(state.voltages[5] == 40.0f);
    CHECK(state.voltages[6] == 40.0f);
  }

  RuntimeHooks hooks = {&state, shouldRun, yieldToVexos};
  CHECK(configureRuntime(hooks) == Status::ok);
  CHECK(runBackgroundLoop() == Status::ok);
  CHECK(state.yields == 1);
  return 0;
}
