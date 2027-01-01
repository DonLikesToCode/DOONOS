#pragma once

#include <stdint.h>

namespace doonos {
namespace config {

static const uint8_t kSchedulerCapacity = 64;
static const uint8_t kMotorPortCount = 21;
static const uint8_t kSmartPortCount = 21;
static const uint8_t kThreeWirePortCount = 8;
static const uint8_t kMotorGroupCapacity = 21;
static const uint8_t kDiagnosticCapacity = 16;
static const uint8_t kSensorPropertySlots = 16;
static const uint8_t kVisionSlots = 8;
static const uint8_t kTelemetryMotorCapacity = 21;
static const uint8_t kTelemetryRecordCapacity = 128;

static const int8_t kMinimumMotorPort = -21;
static const int8_t kMaximumMotorPort = 21;
static const int8_t kMinimumSmartPort = 1;
static const int8_t kMaximumSmartPort = 21;
static const char kMinimumThreeWirePort = 'A';
static const char kMaximumThreeWirePort = 'H';

static const float kMaximumVoltageMillivolts = 12000.0f;
static const float kMaximumMotorVoltageMillivolts =
    kMaximumVoltageMillivolts;
static const float kDefaultMotorCurrentLimitMilliamps = 0.0f;
static const float kDefaultMotorVoltageCompensationMillivolts = 0.0f;
static const float kDefaultSolenoidDebounceSeconds = 0.02f;
static const float kRuntimePeriodSeconds = 0.010f;
static const float kRuntimeTickSeconds = kRuntimePeriodSeconds;

static const uint32_t kRuntimePeriodMilliseconds = 10;
static const uint32_t kRuntimeTickMilliseconds = kRuntimePeriodMilliseconds;
static const uint32_t kRuntimeCheckpointLimitMilliseconds = 50;

static const uintptr_t kVexosJumpTableBase = 0x037FC000UL;

}
}
