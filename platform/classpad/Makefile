ROOT := ../..
BUILD := $(ROOT)/build/classpad
CROSS ?= sh4-elf-
ifeq ($(SDK_DIR),)
$(error Set SDK_DIR to the Hollyhock-2 sdk directory containing sdk.o)
endif
CC := $(CROSS)gcc
CXX := $(CROSS)g++
AS := $(CROSS)as
OBJCOPY := $(CROSS)objcopy
COMMON := -Os -g -ffreestanding -fno-builtin -fno-pie -fno-stack-protector -fshort-wchar -m4-nofpu -mb -ffunction-sections -fdata-sections -I$(ROOT)/include -I$(SDK_DIR)/include -Wall -Wextra
SOURCES := $(wildcard $(ROOT)/src/core/*.c) $(wildcard $(ROOT)/src/render/*.c) ../common/runtime.c bootstrap.c support.c
OBJECTS := $(addprefix $(BUILD)/,$(notdir $(SOURCES:.c=.o))) $(BUILD)/main.o $(BUILD)/start.o
HEADERS := $(wildcard $(ROOT)/include/cdz/*.h) $(ROOT)/src/core/internal.h $(wildcard $(ROOT)/src/core/*.inc) $(wildcard $(ROOT)/src/render/*.inc)
VPATH := $(ROOT)/src/core:$(ROOT)/src/render:../common:.
.PHONY: all clean
all: $(BUILD)/CalcDayZ.bin $(BUILD)/calcdayz.code $(BUILD)/calcdayz.cdza
$(OBJECTS): $(HEADERS) Makefile
$(BUILD):
	mkdir -p $@
$(BUILD)/%.o: %.c | $(BUILD)
	$(CC) $(COMMON) $(EXTRA_FLAGS) -MMD -MP -std=c11 -c $< -o $@
$(BUILD)/main.o: main.cpp | $(BUILD)
	$(CXX) $(COMMON) $(EXTRA_FLAGS) -MMD -MP -std=c++17 -fno-exceptions -fno-rtti -c $< -o $@
$(BUILD)/start.o: start.s | $(BUILD)
	$(AS) -big $< -o $@
$(BUILD)/CalcDayZ.elf: $(OBJECTS) $(SDK_DIR)/sdk.o linker.ld
	$(CC) -m4-nofpu -mb -nostdlib -static -Wl,-T,linker.ld,--gc-sections,-Map=$(BUILD)/CalcDayZ.map $(OBJECTS) $(SDK_DIR)/sdk.o -lgcc -o $@
$(BUILD)/CalcDayZ.bin: $(BUILD)/CalcDayZ.elf
	$(OBJCOPY) --only-section='.bootstrap*' --only-section='.hollyhock*' -O binary $< $@
$(BUILD)/calcdayz.code: $(BUILD)/CalcDayZ.elf
	$(OBJCOPY) --only-section=.text --only-section=.data -O binary $< $@
$(BUILD)/calcdayz.cdza: $(ROOT)/assets/calcdayz.cdza | $(BUILD)
	cp $< $@
clean:
	rm -rf $(BUILD)
-include $(OBJECTS:.o=.d)
