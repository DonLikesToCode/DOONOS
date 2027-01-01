CXX ?= clang++
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Werror -fno-exceptions -fno-rtti
ARM_CXX ?= clang++
ARM_TARGET_FLAGS ?= -target armv7a-none-eabihf -mcpu=cortex-a9 -mfpu=neon-fp16 -mfloat-abi=hard -ffreestanding -nostdlib -fno-exceptions -fno-rtti
BUILD_DIR ?= out
SDK_OBJECTS := $(patsubst src/%.cpp,$(BUILD_DIR)/arm/%.o,$(wildcard src/*.cpp))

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
	@test -n "$(SLOT)" -a "$(SLOT)" -ge 1 -a "$(SLOT)" -le 8 || { echo "set SLOT to a value from 1 through 8"; exit 2; }
	pros upload --target v5 --slot "$(SLOT)" --after none --no-compress-bin "$(BIN)"

clean:
	rm -rf $(BUILD_DIR)
