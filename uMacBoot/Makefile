############################################################################

#
# uMacBoot Makefile.
#
# Copyright (c) 2026, PlutoTramble
#

############################################################################

CROSS ?= m68k-elf-
CC := $(CROSS)gcc
AS := $(CROSS)as
LD := $(CROSS)ld
OBJCOPY := $(CROSS)objcopy

CFLAGS := -m68000 -Os -fomit-frame-pointer -ffreestanding -fno-builtin -fno-strict-aliasing -Wall -Iinclude
ASFLAGS += -m68000 -M
OBJNAMES := boot main
OBJS := $(addprefix build/,$(addsuffix .o,$(OBJNAMES)))

all: bootloader
.PHONY: all bootloader

build:
	mkdir -p $@

build/%.o: src/%.s | build
	$(AS) $(ASFLAGS) -o $@ $<

build/%.o: src/%.c include/umacboot.h | build
	$(CC) $(CFLAGS) -c -o $@ $<

# gcc 2.95 has no -mpcrel
# "link at two addresses and diff" seems to be a technique used across embedded systems
build/umacboot0.elf: $(OBJS) umacboot.ld
	$(LD) -T umacboot.ld -Ttext 0x0 -o $@ $(OBJS)
build/umacboot1m.elf: $$(OBJS_$(1)) umacboot.ld
	$$(LD) -T umacboot.ld -Ttext 0x100000 -o $$@ $$(OBJS_$(1))

build/%.bin: build/%.elf
	$(OBJCOPY) -O binary $< $@

bootloader: build/umacboot0.bin

clean:
	rm -f build/*.o