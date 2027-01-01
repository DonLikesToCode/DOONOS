#include "doonos/telemetry.hpp"

namespace doonos {
namespace telemetry {
namespace {

const int32_t kScale = 1000000;

bool finite(float value) {
  return __builtin_isfinite(value);
}

bool appendCharacter(char* buffer, uint16_t capacity, uint16_t* length,
                     char value) {
  if (*length >= capacity) {
    return false;
  }
  buffer[(*length)++] = value;
  return true;
}

bool appendText(char* buffer, uint16_t capacity, uint16_t* length,
                const char* text) {
  for (uint16_t i = 0; text[i] != '\0'; ++i) {
    if (!appendCharacter(buffer, capacity, length, text[i])) {
      return false;
    }
  }
  return true;
}

bool appendUnsigned(char* buffer, uint16_t capacity, uint16_t* length,
                    uint32_t value) {
  char digits[10];
  uint8_t count = 0;
  do {
    digits[count++] = static_cast<char>('0' + value % 10u);
    value /= 10u;
  } while (value != 0u);
  while (count > 0) {
    if (!appendCharacter(buffer, capacity, length, digits[--count])) {
      return false;
    }
  }
  return true;
}

bool appendSigned(char* buffer, uint16_t capacity, uint16_t* length,
                  int32_t value) {
  if (value < 0 &&
      !appendCharacter(buffer, capacity, length, '-')) {
    return false;
  }
  const uint32_t magnitude =
      value < 0 ? static_cast<uint32_t>(-static_cast<int64_t>(value))
                : static_cast<uint32_t>(value);
  return appendUnsigned(buffer, capacity, length, magnitude);
}

bool appendField(char* buffer, uint16_t capacity, uint16_t* length,
                 int32_t value) {
  return appendCharacter(buffer, capacity, length, ',') &&
         appendSigned(buffer, capacity, length, value);
}

bool formatSample(const Sample& sample, char* buffer, uint16_t capacity,
                  uint16_t* length) {
  *length = 0;
  if (!appendText(buffer, capacity, length, "D1,S") ||
      !appendField(buffer, capacity, length, sample.motorId) ||
      !appendCharacter(buffer, capacity, length, ',')) {
    return false;
  }
  if (!appendUnsigned(buffer, capacity, length, sample.sequence) ||
      !appendCharacter(buffer, capacity, length, ',') ||
      !appendUnsigned(buffer, capacity, length, sample.timeMs) ||
      !appendField(buffer, capacity, length, sample.positionMilliDeg) ||
      !appendField(buffer, capacity, length, sample.targetMilliDeg) ||
      !appendField(buffer, capacity, length, sample.outputMilliV) ||
      !appendField(buffer, capacity, length, sample.kpMicro) ||
      !appendField(buffer, capacity, length, sample.kiMicro) ||
      !appendField(buffer, capacity, length, sample.kdMicro) ||
      !appendField(buffer, capacity, length, sample.kfMicro) ||
      !appendField(buffer, capacity, length, sample.ksMicro) ||
      !appendField(buffer, capacity, length, sample.kvMicro) ||
      !appendField(buffer, capacity, length, sample.kaMicro) ||
      !appendField(buffer, capacity, length, sample.kgMicro) ||
      !appendCharacter(buffer, capacity, length, '\n')) {
    return false;
  }
  return true;
}

bool scaledInteger(float value, double scale, int32_t* result) {
  if (result == 0 || !finite(value)) {
    return false;
  }
  const double scaled = static_cast<double>(value) * scale;
  if (scaled >= 2147483647.5 || scaled < -2147483648.0) {
    return false;
  }
  if (scaled == -2147483648.0) {
    *result = (-2147483647 - 1);
    return true;
  }
  const double rounded =
      scaled < 0.0 ? scaled - 0.5 : scaled + 0.5;
  *result = static_cast<int32_t>(rounded);
  return true;
}

bool parseUnsigned(const char* text, uint16_t length, uint32_t* value) {
  if (length == 0 || value == 0) {
    return false;
  }
  uint32_t parsed = 0;
  for (uint16_t i = 0; i < length; ++i) {
    if (text[i] < '0' || text[i] > '9') {
      return false;
    }
    const uint8_t digit = static_cast<uint8_t>(text[i] - '0');
    if (parsed > (UINT32_MAX - digit) / 10u) {
      return false;
    }
    parsed = parsed * 10u + digit;
  }
  *value = parsed;
  return true;
}

bool parseSigned(const char* text, uint16_t length, int32_t* value) {
  if (length == 0 || value == 0) {
    return false;
  }
  const bool negative = text[0] == '-';
  const uint16_t offset = negative ? 1 : 0;
  if (offset == length) {
    return false;
  }
  uint32_t magnitude = 0;
  if (!parseUnsigned(text + offset, length - offset, &magnitude)) {
    return false;
  }
  const uint32_t maximum =
      negative ? 2147483648u : 2147483647u;
  if (magnitude > maximum) {
    return false;
  }
  if (negative && magnitude == 2147483648u) {
    *value = (-2147483647 - 1);
  } else {
    const int32_t signedMagnitude = static_cast<int32_t>(magnitude);
    *value = negative ? -signedMagnitude : signedMagnitude;
  }
  return true;
}

bool nextToken(const char* line, uint16_t length, uint16_t* cursor,
               const char** token, uint16_t* tokenLength) {
  if (*cursor >= length || token == 0 || tokenLength == 0) {
    return false;
  }
  const uint16_t start = *cursor;
  while (*cursor < length && line[*cursor] != ',') {
    ++(*cursor);
  }
  *token = line + start;
  *tokenLength = static_cast<uint16_t>(*cursor - start);
  if (*cursor < length) {
    ++(*cursor);
  }
  return *tokenLength != 0;
}

bool tokenEquals(const char* token, uint16_t length, const char* expected) {
  uint16_t expectedLength = 0;
  while (expected[expectedLength] != '\0') {
    ++expectedLength;
  }
  if (length != expectedLength) {
    return false;
  }
  for (uint16_t i = 0; i < length; ++i) {
    if (token[i] != expected[i]) {
      return false;
    }
  }
  return true;
}

Status parseSampleLine(const char* line, uint16_t length, Sample* sample) {
  if (line == 0 || sample == 0) {
    return Status::invalid_argument;
  }
  while (length > 0 && (line[length - 1] == '\r' || line[length - 1] == '\n')) {
    --length;
  }
  if (length > Protocol::kMaxLineBytes) {
    return Status::capacity_exceeded;
  }

  uint16_t cursor = 0;
  const char* token = 0;
  uint16_t tokenLength = 0;
  int32_t motorId = 0;
  uint32_t sequence = 0;
  uint32_t timeMs = 0;
  if (!nextToken(line, length, &cursor, &token, &tokenLength) ||
      !tokenEquals(token, tokenLength, "D1") ||
      !nextToken(line, length, &cursor, &token, &tokenLength) ||
      !tokenEquals(token, tokenLength, "S") ||
      !nextToken(line, length, &cursor, &token, &tokenLength) ||
      !parseSigned(token, tokenLength, &motorId) || motorId < -32768 ||
      motorId > 32767 ||
      !nextToken(line, length, &cursor, &token, &tokenLength) ||
      !parseUnsigned(token, tokenLength, &sequence) ||
      !nextToken(line, length, &cursor, &token, &tokenLength) ||
      !parseUnsigned(token, tokenLength, &timeMs)) {
    return Status::invalid_argument;
  }

  int32_t values[11];
  for (uint8_t i = 0; i < 11; ++i) {
    if (!nextToken(line, length, &cursor, &token, &tokenLength) ||
        !parseSigned(token, tokenLength, &values[i])) {
      return Status::invalid_argument;
    }
  }
  if (cursor != length || (length > 0 && line[length - 1] == ',')) {
    return Status::invalid_argument;
  }

  sample->motorId = static_cast<int16_t>(motorId);
  sample->sequence = sequence;
  sample->timeMs = timeMs;
  sample->positionMilliDeg = values[0];
  sample->targetMilliDeg = values[1];
  sample->outputMilliV = values[2];
  sample->kpMicro = values[3];
  sample->kiMicro = values[4];
  sample->kdMicro = values[5];
  sample->kfMicro = values[6];
  sample->ksMicro = values[7];
  sample->kvMicro = values[8];
  sample->kaMicro = values[9];
  sample->kgMicro = values[10];
  return Status::ok;
}

}

Protocol::Protocol()
    : io_{},
      motors_{},
      records_{},
      lineBuffer_{},
      motorCount_(0),
      recordHead_(0),
      recordCount_(0),
      replayIndex_(0),
      lineLength_(0),
      pendingReplaySample_{},
      timeMs_(0),
      fractionalMilliseconds_(0.0),
      configured_(false),
      recording_(false),
      replaying_(false),
      replayFromStorage_(false),
      storageReplayEmitted_(false),
      hasPendingReplaySample_(false),
      droppingLine_(false),
      schedulerRegistered_(false) {}

Protocol::~Protocol() {
  unregisterFromScheduler();
}

Status Protocol::configure(const IO& io) {
  io_ = io;
  configured_ = true;
  lineLength_ = 0;
  droppingLine_ = false;
  return Status::ok;
}

Status Protocol::attachMotor(int16_t motorId, hardware::ServoMotor& motor) {
  MotorEntry* existing = findMotor(motorId);
  if (existing != 0) {
    existing->motor = &motor;
    return Status::ok;
  }
  for (uint8_t i = 0; i < motorCount_; ++i) {
    if (motors_[i].motor == &motor) {
      return Status::invalid_argument;
    }
  }
  if (motorCount_ == kMaxMotors) {
    return Status::capacity_exceeded;
  }
  motors_[motorCount_++] = MotorEntry{motorId, &motor, 0};
  return Status::ok;
}

void Protocol::detachMotor(int16_t motorId) {
  for (uint8_t i = 0; i < motorCount_; ++i) {
    if (motors_[i].motorId == motorId) {
      for (uint8_t j = i; j + 1 < motorCount_; ++j) {
        motors_[j] = motors_[j + 1];
      }
      motors_[--motorCount_] = MotorEntry{};
      return;
    }
  }
}

Status Protocol::registerWithScheduler() {
  const Status status = scheduler().registerTask(this);
  if (status == Status::ok) {
    schedulerRegistered_ = true;
  }
  return status;
}

void Protocol::unregisterFromScheduler() {
  if (schedulerRegistered_) {
    scheduler().unregisterTask(this);
    schedulerRegistered_ = false;
  }
}

Status Protocol::capture(int16_t motorId, uint32_t timeMs) {
  if (!configured_) {
    return Status::not_configured;
  }
  MotorEntry* entry = findMotor(motorId);
  if (entry == 0 || entry->motor == 0) {
    return Status::not_configured;
  }

  float position = 0.0f;
  const Status positionStatus = entry->motor->measuredPosition(&position);
  if (positionStatus != Status::ok) {
    return positionStatus;
  }
  const float target = entry->motor->targetPosition();
  const float output = entry->motor->commandedVoltage();
  const control::Gains& gains = entry->motor->controllerGains();

  Sample sample = {};
  sample.motorId = motorId;
  sample.sequence = entry->nextSequence;
  sample.timeMs = timeMs;
  if (!scaledInteger(position, 1000.0, &sample.positionMilliDeg) ||
      !scaledInteger(target, 1000.0, &sample.targetMilliDeg) ||
      !scaledInteger(output, 1.0, &sample.outputMilliV) ||
      !scaledInteger(gains.kP, static_cast<double>(kScale), &sample.kpMicro) ||
      !scaledInteger(gains.kI, static_cast<double>(kScale), &sample.kiMicro) ||
      !scaledInteger(gains.kD, static_cast<double>(kScale), &sample.kdMicro) ||
      !scaledInteger(gains.kF, static_cast<double>(kScale), &sample.kfMicro) ||
      !scaledInteger(gains.kS, static_cast<double>(kScale), &sample.ksMicro) ||
      !scaledInteger(gains.kV, static_cast<double>(kScale), &sample.kvMicro) ||
      !scaledInteger(gains.kA, static_cast<double>(kScale), &sample.kaMicro) ||
      !scaledInteger(gains.kG, static_cast<double>(kScale), &sample.kgMicro)) {
    return Status::invalid_argument;
  }

  char line[kMaxLineBytes];
  uint16_t length = 0;
  if (!formatSample(sample, line, sizeof(line), &length)) {
    return Status::capacity_exceeded;
  }
  Status storageStatus = Status::not_configured;
  if (recording_) {
    storeSample(sample);
    if (io_.storage.present == 0 || io_.storage.append == 0) {
      storageStatus = Status::not_configured;
    } else if (!io_.storage.present(io_.storage.context)) {
      storageStatus = Status::unsupported;
    } else {
      storageStatus =
          io_.storage.append(io_.storage.context, line, length);
    }
  }
  const Status serialStatus =
      io_.serial.write == 0
          ? Status::not_configured
          : io_.serial.write(io_.serial.context, line, length);
  if (recording_ && storageStatus != Status::ok) {
    ++entry->nextSequence;
    return storageStatus;
  }
  if (io_.serial.write != 0 && serialStatus != Status::ok) {
    if (recording_ || storageStatus == Status::ok) {
      ++entry->nextSequence;
    }
    return serialStatus;
  }
  if (storageStatus == Status::ok || serialStatus == Status::ok) {
    ++entry->nextSequence;
    return Status::ok;
  }
  return serialStatus;
}

Status Protocol::processLine(const char* line, uint16_t length) {
  if (line == 0) {
    return Status::invalid_argument;
  }
  while (length > 0 && (line[length - 1] == '\r' || line[length - 1] == '\n')) {
    --length;
  }
  if (length > kMaxLineBytes) {
    return Status::capacity_exceeded;
  }

  uint16_t cursor = 0;
  const char* token = 0;
  uint16_t tokenLength = 0;
  if (!nextToken(line, length, &cursor, &token, &tokenLength) ||
      !tokenEquals(token, tokenLength, "D1")) {
    return Status::invalid_argument;
  }
  if (!nextToken(line, length, &cursor, &token, &tokenLength) ||
      !tokenEquals(token, tokenLength, "G")) {
    return Status::unsupported;
  }

  int32_t values[9];
  for (uint8_t i = 0; i < 9; ++i) {
    if (!nextToken(line, length, &cursor, &token, &tokenLength) ||
        !parseSigned(token, tokenLength, &values[i])) {
      return Status::invalid_argument;
    }
  }
  if (cursor != length || (length > 0 && line[length - 1] == ',') ||
      values[0] < -32768 || values[0] > 32767) {
    return Status::invalid_argument;
  }
  MotorEntry* entry = findMotor(static_cast<int16_t>(values[0]));
  if (entry == 0 || entry->motor == 0) {
    return Status::not_configured;
  }

  const float scale = 1.0e-6f;
  const control::Gains gains = {
      static_cast<float>(values[1]) * scale,
      static_cast<float>(values[2]) * scale,
      static_cast<float>(values[3]) * scale,
      static_cast<float>(values[4]) * scale,
      static_cast<float>(values[5]) * scale,
      static_cast<float>(values[6]) * scale,
      static_cast<float>(values[7]) * scale,
      static_cast<float>(values[8]) * scale};
  return entry->motor->setControllerGains(gains);
}

Status Protocol::poll() {
  if (!configured_) {
    return Status::not_configured;
  }
  if (io_.serial.read == 0) {
    return Status::not_configured;
  }
  char input[kReadCapacity];
  uint16_t bytesRead = 0;
  const Status readStatus =
      io_.serial.read(io_.serial.context, input, sizeof(input), &bytesRead);
  if (readStatus != Status::ok) {
    return readStatus;
  }
  if (bytesRead > sizeof(input)) {
    return Status::invalid_argument;
  }

  Status result = Status::ok;
  for (uint16_t i = 0; i < bytesRead; ++i) {
    const char value = input[i];
    if (value == '\n') {
      if (droppingLine_) {
        if (result == Status::ok) {
          result = Status::capacity_exceeded;
        }
      } else if (lineLength_ > 0) {
        const Status lineStatus = processLine(lineBuffer_, lineLength_);
        if (lineStatus != Status::ok && result == Status::ok) {
          result = lineStatus;
        }
      }
      lineLength_ = 0;
      droppingLine_ = false;
    } else if (!droppingLine_) {
      if (lineLength_ >= kMaxLineBytes) {
        droppingLine_ = true;
      } else {
        lineBuffer_[lineLength_++] = value;
      }
    }
  }
  return result;
}

Status Protocol::periodicUpdate(float dt) {
  if (!finite(dt) || dt <= 0.0f) {
    return Status::invalid_argument;
  }
  if (!configured_) {
    return Status::not_configured;
  }

  const double elapsedMilliseconds =
      static_cast<double>(dt) * 1000.0 + fractionalMilliseconds_;
  if (__builtin_isfinite(elapsedMilliseconds) == 0 ||
      elapsedMilliseconds >= 4294967296.0) {
    return Status::invalid_argument;
  }
  const uint32_t wholeMilliseconds =
      static_cast<uint32_t>(elapsedMilliseconds);
  timeMs_ += wholeMilliseconds;
  fractionalMilliseconds_ =
      elapsedMilliseconds - static_cast<double>(wholeMilliseconds);

  if (io_.serial.read != 0) {
    const Status pollStatus = poll();
    if (pollStatus != Status::ok) {
      return pollStatus;
    }
  }

  const bool serialSinkConfigured = io_.serial.write != 0;
  bool storageSinkConfigured = false;
  Status storageStatus = Status::ok;
  if (recording_) {
    if (io_.storage.present == 0 || io_.storage.append == 0) {
      storageStatus = Status::not_configured;
    } else if (!io_.storage.present(io_.storage.context)) {
      storageStatus = Status::unsupported;
    } else {
      storageSinkConfigured = true;
    }
  }
  const bool sinkConfigured =
      serialSinkConfigured || storageSinkConfigured;
  if (!sinkConfigured) {
    return storageStatus;
  }

  Status result = storageStatus;
  for (uint8_t i = 0; i < motorCount_; ++i) {
    const Status status = capture(motors_[i].motorId, timeMs_);
    if (status != Status::ok && result == Status::ok) {
      result = status;
    }
  }
  return result;
}

Status Protocol::setRecording(bool enabled) {
  if (!enabled) {
    recording_ = false;
    return Status::ok;
  }
  if (!configured_ || io_.storage.present == 0 || io_.storage.append == 0) {
    return Status::not_configured;
  }
  if (!io_.storage.present(io_.storage.context)) {
    return Status::unsupported;
  }
  recording_ = true;
  return Status::ok;
}

bool Protocol::recording() const {
  return recording_;
}

Status Protocol::beginReplay() {
  if (recordCount_ == 0) {
    return Status::not_configured;
  }
  replayIndex_ = 0;
  replaying_ = true;
  replayFromStorage_ = false;
  storageReplayEmitted_ = false;
  hasPendingReplaySample_ = false;
  return Status::ok;
}

Status Protocol::beginStorageReplay() {
  if (!configured_ || io_.storage.present == 0 ||
      io_.storage.readRecord == 0 || io_.serial.write == 0) {
    return Status::not_configured;
  }
  if (!io_.storage.present(io_.storage.context)) {
    return Status::unsupported;
  }
  replayIndex_ = 0;
  replaying_ = true;
  replayFromStorage_ = true;
  storageReplayEmitted_ = false;
  hasPendingReplaySample_ = false;
  return Status::ok;
}

Status Protocol::replayNext(bool* emitted) {
  if (emitted == 0) {
    return Status::invalid_argument;
  }
  *emitted = false;
  if (!replaying_) {
    return Status::not_configured;
  }
  if (replayFromStorage_) {
    if (!hasPendingReplaySample_) {
      char line[kMaxLineBytes];
      uint16_t length = 0;
      const Status readStatus = io_.storage.readRecord(
          io_.storage.context, line, sizeof(line), &length);
      if (readStatus != Status::ok) {
        if (!storageReplayEmitted_ && recordCount_ > 0 &&
            (readStatus == Status::not_configured ||
             readStatus == Status::unsupported)) {
          replayFromStorage_ = false;
          replayIndex_ = 0;
        } else {
          return readStatus;
        }
      } else if (length > sizeof(line)) {
        return Status::capacity_exceeded;
      } else if (length == 0) {
        if (!storageReplayEmitted_ && recordCount_ > 0) {
          replayFromStorage_ = false;
          replayIndex_ = 0;
        } else {
          replaying_ = false;
          return Status::ok;
        }
      } else {
        const Status parseStatus =
            parseSampleLine(line, length, &pendingReplaySample_);
        if (parseStatus != Status::ok) {
          return parseStatus;
        }
        hasPendingReplaySample_ = true;
      }
    }
    if (replayFromStorage_ && hasPendingReplaySample_) {
      const Status writeStatus = writeSample(pendingReplaySample_);
      if (writeStatus != Status::ok) {
        return writeStatus;
      }
      hasPendingReplaySample_ = false;
      storageReplayEmitted_ = true;
      *emitted = true;
      return Status::ok;
    }
  }
  if (replayIndex_ >= recordCount_) {
    replaying_ = false;
    return Status::ok;
  }
  const uint8_t index = static_cast<uint8_t>(
      (recordHead_ + replayIndex_) % kRecordCapacity);
  const Status status = writeSample(records_[index]);
  if (status != Status::ok) {
    return status;
  }
  ++replayIndex_;
  *emitted = true;
  return Status::ok;
}

void Protocol::endReplay() {
  replaying_ = false;
  replayIndex_ = 0;
  replayFromStorage_ = false;
  storageReplayEmitted_ = false;
  hasPendingReplaySample_ = false;
}

uint8_t Protocol::recordedCount() const {
  return recordCount_;
}

void Protocol::storeSample(const Sample& sample) {
  uint8_t index = 0;
  if (recordCount_ < kRecordCapacity) {
    index = static_cast<uint8_t>(
        (recordHead_ + recordCount_) % kRecordCapacity);
    ++recordCount_;
  } else {
    index = recordHead_;
    recordHead_ =
        static_cast<uint8_t>((recordHead_ + 1) % kRecordCapacity);
  }
  records_[index] = sample;
}

Status Protocol::writeSample(const Sample& sample) {
  if (!configured_ || io_.serial.write == 0) {
    return Status::not_configured;
  }
  char line[kMaxLineBytes];
  uint16_t length = 0;
  if (!formatSample(sample, line, sizeof(line), &length)) {
    return Status::capacity_exceeded;
  }
  return io_.serial.write(io_.serial.context, line, length);
}

Protocol::MotorEntry* Protocol::findMotor(int16_t motorId) {
  for (uint8_t i = 0; i < motorCount_; ++i) {
    if (motors_[i].motorId == motorId) {
      return &motors_[i];
    }
  }
  return 0;
}

const Protocol::MotorEntry* Protocol::findMotor(int16_t motorId) const {
  for (uint8_t i = 0; i < motorCount_; ++i) {
    if (motors_[i].motorId == motorId) {
      return &motors_[i];
    }
  }
  return 0;
}

}
}
