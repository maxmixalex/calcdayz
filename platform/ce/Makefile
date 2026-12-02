NAME = CDZ
DESCRIPTION = CalcDayZ
COMPRESSED = YES
ARCHIVED = YES
OUTPUT_MAP = YES
BSSHEAP_HIGH = 0xD112C6
STACK_HIGH = 0xD13FD7
SRCDIR = src
OBJDIR = build/ce/obj
BINDIR = build/ce
EXTRA_C_SOURCES = platform/ce/main.c platform/ce/storage.c platform/ce/catalog.c platform/ce/resources.c platform/common/runtime.c
EXTRA_ASM_SOURCES = platform/ce/entry.s
EXTRA_LDFLAGS = -Tplatform/ce/memory.ld
DEPS = platform/ce/memory.ld
CFLAGS = -Wall -Wextra -Oz -fno-inline-functions -std=c11 -Iinclude -DCDZ_EXTERNAL_ITEMS=1 -mllvm -z80-frame-bias-policy=auto
CXXFLAGS = $(CFLAGS)
include $(shell cedev-config --makefile)
