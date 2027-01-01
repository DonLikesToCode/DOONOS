# host compiler configuration
CXX ?= clang++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Werror -fno-exceptions -fno-rtti

# arm compiler configuration
ARM_CXX ?= clang++
ARM_TARGET_FLAGS ?= -target armv7a-none-eabihf -mcpu=cortex-a9 -mfpu=neon-fp16 -mfloat-abi=hard -ffreestanding -nostdlib -fno-exceptions -fno-rtti

# output directory configuration
BUILD_DIR ?= out

# program slot range defaults
PROGRAM_SLOT_MIN ?= 1
PROGRAM_SLOT_MAX ?= 8

# guarded pros upload defaults
PROS ?= pros
PROS_TARGET ?= v5
UPLOAD_AFTER ?= none
UPLOAD_BIN_FLAGS ?= --no-compress-bin

HOST_TESTS := $(BUILD_DIR)/pid_test $(BUILD_DIR)/motor_test $(BUILD_DIR)/three_wire_test $(BUILD_DIR)/sensors_test
UNIT_TEST_SOURCES := src/pid.cpp src/runtime.cpp src/motor.cpp src/input.cpp src/three_wire.cpp src/sensors.cpp src/simulation.cpp src/telemetry.cpp tests/unit/test_runner.cpp
ARM_SOURCES := src/pid.cpp src/runtime.cpp src/motor.cpp src/input.cpp src/three_wire.cpp src/sensors.cpp src/simulation.cpp src/telemetry.cpp example_robot.cpp
ARM_OBJECTS := $(addprefix $(BUILD_DIR)/arm/,$(notdir $(ARM_SOURCES:.cpp=.o)))

.PHONY: all build host-test test arm-objects upload clean

all: host-test

$(BUILD_DIR):
	mkdir -p $@

$(BUILD_DIR)/arm: | $(BUILD_DIR)
	mkdir -p $@

$(BUILD_DIR)/pid_test: src/pid.cpp tests/pid_test.cpp include/doonos/pid.hpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -Iinclude src/pid.cpp tests/pid_test.cpp -o $@

$(BUILD_DIR)/motor_test: src/pid.cpp src/runtime.cpp src/motor.cpp tests/motor_test.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -Iinclude $^ -o $@

$(BUILD_DIR)/three_wire_test: src/pid.cpp src/runtime.cpp src/input.cpp src/three_wire.cpp tests/three_wire_test.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -Iinclude $^ -o $@

$(BUILD_DIR)/sensors_test: src/pid.cpp src/runtime.cpp src/input.cpp src/sensors.cpp tests/sensors_test.cpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -Iinclude $^ -o $@

host-test: $(HOST_TESTS)
	@for test in $(HOST_TESTS); do ./$$test || exit $$?; done

$(BUILD_DIR)/unit_test_runner: $(UNIT_TEST_SOURCES) | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -Iinclude $(UNIT_TEST_SOURCES) -o $@

test: $(BUILD_DIR)/unit_test_runner
	@./$<

build: arm-objects

arm-objects: $(ARM_OBJECTS)

$(BUILD_DIR)/arm/%.o: src/%.cpp | $(BUILD_DIR)/arm
	$(ARM_CXX) $(ARM_TARGET_FLAGS) -Iinclude -c $< -o $@

$(BUILD_DIR)/arm/example_robot.o: example_robot.cpp | $(BUILD_DIR)/arm
	$(ARM_CXX) $(ARM_TARGET_FLAGS) -Iinclude -c $< -o $@

upload:
	@test "$(DOONOS_ABI_VALIDATED)" = "1" || { echo "refusing upload before VEXos ABI validation"; exit 2; }
	@test -n "$(BIN)" -a -f "$(BIN)" || { echo "set BIN to a validated V5 program image"; exit 2; }
	@test -n "$(SLOT)" -a "$(SLOT)" -ge $(PROGRAM_SLOT_MIN) -a "$(SLOT)" -le $(PROGRAM_SLOT_MAX) || { echo "set SLOT to a value from $(PROGRAM_SLOT_MIN) through $(PROGRAM_SLOT_MAX)"; exit 2; }
	$(PROS) upload --target $(PROS_TARGET) --slot "$(SLOT)" --after $(UPLOAD_AFTER) $(UPLOAD_BIN_FLAGS) "$(BIN)"

clean:
	rm -rf $(BUILD_DIR)
