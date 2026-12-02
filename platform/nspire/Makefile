ROOT := ../..
BUILD := $(ROOT)/build/nspire
SOURCES := $(wildcard $(ROOT)/src/core/*.c) $(wildcard $(ROOT)/src/render/*.c) ../common/runtime.c main.c
OBJECTS := $(addprefix $(BUILD)/,$(notdir $(SOURCES:.c=.o)))
HEADERS := $(wildcard $(ROOT)/include/cdz/*.h) $(ROOT)/src/core/internal.h $(wildcard $(ROOT)/src/core/*.inc) $(wildcard $(ROOT)/src/render/*.inc)
CC := nspire-gcc
SDK := $(shell nspire-tools path)
CFLAGS := -std=c11 -Os -Wall -Wextra -marm -I$(ROOT)/include -ffunction-sections -fdata-sections -MMD -MP
LDFLAGS := -Wl,--gc-sections,-Map=$(BUILD)/CalcDayZ.map
VPATH := $(ROOT)/src/core:$(ROOT)/src/render:../common:.
.PHONY: all clean
all: $(BUILD)/CalcDayZ.tns $(BUILD)/calcdayz.cdza.tns
$(OBJECTS): $(HEADERS) Makefile
$(BUILD):
	mkdir -p $@
$(BUILD)/%.o: %.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@
$(BUILD)/CalcDayZ.elf: $(OBJECTS)
	$(MAKE) -C $(SDK)/system
	arm-none-eabi-gcc -mcpu=arm926ej-s -marm -nostdlib -static -Wl,--pic-veneer,--emit-relocs,-T,$(SDK)/system/ldscript $(SDK)/system/crt0.o $(SDK)/system/crti.o $^ $(LDFLAGS) -L$(SDK)/lib -Wl,--start-group -lndls -lsyscalls -lnspireio -lm -lc -Wl,--end-group -lgcc $(SDK)/system/crtn.o -o $@
$(BUILD)/CalcDayZ.tns: $(BUILD)/CalcDayZ.elf
	genzehn --input $< --output $@.zehn --name CalcDayZ
	make-prg $@.zehn $@
	rm $@.zehn
$(BUILD)/calcdayz.cdza.tns: $(ROOT)/assets/calcdayz.cdza | $(BUILD)
	cp $< $@
clean:
	rm -rf $(BUILD)
-include $(OBJECTS:.o=.d)
