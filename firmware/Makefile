CROSS ?= arm-none-eabi-
CXX := $(CROSS)g++
CXXFLAGS := -std=c++20 -mcpu=cortex-m4 -mthumb -mfloat-abi=soft -Os -g -Wall -Wextra \
  -ffreestanding -fno-exceptions -fno-rtti -fno-threadsafe-statics -fstack-protector-strong \
  -fno-tree-loop-distribute-patterns -ffunction-sections -fdata-sections -fno-delete-null-pointer-checks
LDFLAGS := -nostdlib -Wl,--gc-sections -T src/nrf52/linker.ld
SRC := src/nrf52/startup.cpp src/nrf52/hal_nrf52.cpp src/main.cpp src/apps.cpp src/gfx.cpp src/logic.cpp

all: build/kidwatch.bin

build/kidwatch.elf: $(SRC) $(wildcard src/*.h) src/nrf52/linker.ld
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(SRC) $(LDFLAGS) -lgcc -o $@

build/kidwatch.bin: build/kidwatch.elf tools/add_crc.py
	$(CROSS)objcopy -O binary $< build/raw.bin
	python3 tools/add_crc.py $(CROSS)nm $< build/raw.bin $@

flash: build/kidwatch.bin
	openocd -f interface/stlink.cfg -f target/nrf52.cfg -c "program $< 0x0 verify reset exit"

clean:
	rm -rf build

.PHONY: all flash clean
