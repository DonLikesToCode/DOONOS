#pragma once

#include "doonos/motor.hpp"
#include "doonos/runtime.hpp"
#include "doonos/status.hpp"

#include <stdint.h>

namespace doonos {
namespace telemetry {

struct SerialIO {
  void* context;
  Status (*read)(void* context, char* buffer, uint16_t capacity,
                 uint16_t* bytesRead);
  Status (*write)(void* context, const char* buffer, uint16_t length);
};

struct StorageIO {
  void* context;
  bool (*present)(void* context);
  Status (*append)(void* context, const char* buffer, uint16_t length);
  Status (*readRecord)(void* context, char* buffer, uint16_t capacity,
                       uint16_t* length);
};

struct IO {
  SerialIO serial;
  StorageIO storage;
};

struct Sample {
  int16_t motorId;
  uint32_t sequence;
  uint32_t timeMs;
  int32_t positionMilliDeg;
  int32_t targetMilliDeg;
  int32_t outputMilliV;
  int32_t kpMicro;
  int32_t kiMicro;
  int32_t kdMicro;
  int32_t kfMicro;
  int32_t ksMicro;
  int32_t kvMicro;
  int32_t kaMicro;
  int32_t kgMicro;
};

class Protocol : public PeriodicTask {
 public:
  static const uint8_t kMaxMotors = 21;
  static const uint8_t kRecordCapacity = 128;
  static const uint16_t kMaxLineBytes = 192;
  static const uint16_t kReadCapacity = 64;

  Protocol();
  ~Protocol() override;

  Status configure(const IO& io);
  Status attachMotor(int16_t motorId, hardware::ServoMotor& motor);
  void detachMotor(int16_t motorId);
  Status registerWithScheduler();
  void unregisterFromScheduler();

  Status capture(int16_t motorId, uint32_t timeMs);
  Status processLine(const char* line, uint16_t length);
  Status poll();
  Status periodicUpdate(float dt) override;

  Status setRecording(bool enabled);
  bool recording() const;
  Status beginReplay();
  Status beginStorageReplay();
  Status replayNext(bool* emitted);
  void endReplay();
  uint8_t recordedCount() const;

 private:
  struct MotorEntry {
    int16_t motorId;
    hardware::ServoMotor* motor;
    uint32_t nextSequence;
  };

  void storeSample(const Sample& sample);
  Status writeSample(const Sample& sample);
  MotorEntry* findMotor(int16_t motorId);
  const MotorEntry* findMotor(int16_t motorId) const;

  IO io_;
  MotorEntry motors_[kMaxMotors];
  Sample records_[kRecordCapacity];
  char lineBuffer_[kMaxLineBytes];
  uint8_t motorCount_;
  uint8_t recordHead_;
  uint8_t recordCount_;
  uint8_t replayIndex_;
  uint16_t lineLength_;
  Sample pendingReplaySample_;
  uint32_t timeMs_;
  double fractionalMilliseconds_;
  bool configured_;
  bool recording_;
  bool replaying_;
  bool replayFromStorage_;
  bool storageReplayEmitted_;
  bool hasPendingReplaySample_;
  bool droppingLine_;
  bool schedulerRegistered_;
};

}
}
