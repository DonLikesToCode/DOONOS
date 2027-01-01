#include "doonos.h"

namespace {

doonos::Status toggleSolenoid(void* context) {
  if (context == 0) {
    return doonos::Status::invalid_argument;
  }
  return static_cast<doonos::hardware::Solenoid*>(context)->toggle();
}

}

doonos::Status runExampleRobot(
    const doonos::hardware::MotorIO& motorIO,
    const doonos::hardware::ThreeWireIO& threeWireIO,
    const doonos::hardware::SensorIO& sensorIO,
    const doonos::hardware::ControllerIO& controllerIO,
    const doonos::hardware::RadioLinkIO& radioLinkIO,
    const doonos::RuntimeHooks& runtimeHooks) {
  using namespace doonos;
  using namespace doonos::hardware;

  Status status = installMotorIO(&motorIO);
  if (status != Status::ok) {
    return status;
  }
  status = installThreeWireIO(&threeWireIO);
  if (status != Status::ok) {
    return status;
  }
  status = installSensorIO(&sensorIO);
  if (status != Status::ok) {
    return status;
  }
  status = installControllerIO(&controllerIO);
  if (status != Status::ok) {
    return status;
  }
  status = installRadioLinkIO(&radioLinkIO);
  if (status != Status::ok) {
    return status;
  }

  Motor leftFront(1, Gearset::green, MotorType::standard_11w);
  Motor leftRear(2, Gearset::green, MotorType::standard_11w);
  Motor rightFront(-3, Gearset::green, MotorType::standard_11w);
  Motor rightRear(-4, Gearset::green, MotorType::standard_11w);
  MotorGroup drivetrain;
  if ((status = drivetrain.add(leftFront)) != Status::ok ||
      (status = drivetrain.add(leftRear)) != Status::ok ||
      (status = drivetrain.add(rightFront)) != Status::ok ||
      (status = drivetrain.add(rightRear)) != Status::ok) {
    return status;
  }
  if ((status = leftFront.setSlewRate(12000.0f)) != Status::ok ||
      (status = leftRear.setSlewRate(12000.0f)) != Status::ok ||
      (status = rightFront.setSlewRate(12000.0f)) != Status::ok ||
      (status = rightRear.setSlewRate(12000.0f)) != Status::ok) {
    return status;
  }
  status = drivetrain.setVoltage(0.0f);
  if (status != Status::ok) {
    return status;
  }

  Motor leader(5, Gearset::blue, MotorType::standard_11w);
  Motor follower(-6, Gearset::blue, MotorType::standard_11w);
  if ((status = follower.follow(leader, true)) != Status::ok) {
    return status;
  }

  const control::Gains armGains = {18.0f, 0.0f, 0.4f, 0.0f,
                                    0.0f, 0.0f, 0.0f, 900.0f};
  ServoMotor arm(7, Gearset::red, MotorType::standard_5_5w, armGains);
  if ((status = arm.setSoftLimits(0.0f, 120.0f)) != Status::ok ||
      (status = arm.setMoveRate(45.0f)) != Status::ok ||
      (status = arm.setControllerTolerance(1.0f, 2.0f)) != Status::ok ||
      (status = arm.setTargetPosition(45.0f)) != Status::ok) {
    return status;
  }

  Solenoid piston('A');
  Controller primary(1);
  if ((status = piston.bindToggle(primary.a.input())) != Status::ok) {
    return status;
  }
  Trigger leftBumper(primary.l1.input(), 0.04f);
  Trigger rightBumper(primary.r1.input(), 0.04f);
  Trigger bothBumpers(BooleanInput{0, 0}, 0.02f);
  if ((status = bothBumpers.setAllOf(leftBumper, rightBumper)) != Status::ok ||
      (status = bothBumpers.onTrue(toggleSolenoid, &piston)) != Status::ok) {
    return status;
  }

  InertialSensor inertial(8);
  RotationSensor rotation(9);
  OpticalSensor optical(10);
  DistanceSensor distance(11);
  GPSSensor gps(12);
  VisionSensor vision(13);
  if ((status = inertial.setContinuousInput(0.0f, 360.0f)) != Status::ok ||
      (status = inertial.setFilterAlpha(0.25f)) != Status::ok ||
      (status = rotation.setFilterAlpha(0.2f)) != Status::ok) {
    return status;
  }

  float sensorValue = 0.0f;
  bool connected = false;
  RadioLink radio;
  if ((status = inertial.heading(&sensorValue)) != Status::ok ||
      (status = rotation.position(&sensorValue)) != Status::ok ||
      (status = optical.hue(&sensorValue)) != Status::ok ||
      (status = distance.millimeters(&sensorValue)) != Status::ok ||
      (status = gps.heading(&sensorValue)) != Status::ok ||
      (status = vision.objectCount(&sensorValue)) != Status::ok ||
      (status = primary.axis(ControllerAxis::left_y, &sensorValue)) !=
          Status::ok ||
      (status = radio.connected(&connected)) != Status::ok) {
    return status;
  }

  status = configureRuntime(runtimeHooks);
  if (status != Status::ok) {
    return status;
  }
  return runBackgroundLoop();
}
