# host compiler configuration
CXX ?= clang++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Werror -fno-exceptions -fno-rtti

# arm compiler configuration
ARM_CXX ?= clang++
ARM_TARGET_FLAGS ?= -target armv7a-none-eabihf -mcpu=cortex-a9 -mfpu=neon-fp16 -mfloat-abi=hard -ffreestanding -nostdlib -fno-exceptions -fno-rtti

# output directory configuration
BUILD_DIR ?= out
SDK_OBJECTS := $(patsubst src/%.cpp,$(BUILD_DIR)/arm/%.o,$(wildcard src/*.cpp))

# program slot range defaults
PROGRAM_SLOT_MIN ?= 1
PROGRAM_SLOT_MAX ?= 8

# guarded pros upload defaults
PROS ?= pros
PROS_TARGET ?= v5
UPLOAD_AFTER ?= none
UPLOAD_BIN_FLAGS ?= --no-compress-bin

.PHONY: build clean upload

build: $(SDK_OBJECTS) $(BUILD_DIR)/arm/main.o

$(BUILD_DIR)/arm/%.o: src/%.cpp | $(BUILD_DIR)/arm
	$(ARM_CXX) $(ARM_TARGET_FLAGS) -Iinclude -c $< -o $@

$(BUILD_DIR)/arm/main.o: main.cpp | $(BUILD_DIR)/arm
	$(ARM_CXX) $(ARM_TARGET_FLAGS) -Iinclude -c $< -o $@

$(BUILD_DIR)/arm: | $(BUILD_DIR)
	mkdir -p $@

$(BUILD_DIR):
	mkdir -p $@

upload:
	@test "$(DOONOS_ABI_VALIDATED)" = "1" || { echo "refusing upload before VEXos ABI validation"; exit 2; }
	@test -n "$(BIN)" -a -f "$(BIN)" || { echo "set BIN to a validated V5 program image"; exit 2; }
	@test -n "$(SLOT)" -a "$(SLOT)" -ge $(PROGRAM_SLOT_MIN) -a "$(SLOT)" -le $(PROGRAM_SLOT_MAX) || { echo "set SLOT to a value from $(PROGRAM_SLOT_MIN) through $(PROGRAM_SLOT_MAX)"; exit 2; }
	$(PROS) upload --target $(PROS_TARGET) --slot "$(SLOT)" --after $(UPLOAD_AFTER) $(UPLOAD_BIN_FLAGS) "$(BIN)"

clean:
	rm -rf $(BUILD_DIR)
