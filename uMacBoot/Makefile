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

HOSTCC ?= cc
HOSTCFLAGS ?= -O2 -Wall -Wextra

CFLAGS := -m68000 -Os -fomit-frame-pointer -ffreestanding -fno-builtin -fno-strict-aliasing -Wall -Iinclude
ASFLAGS += -m68000 -M --register-prefix-optional
OBJNAMES := boot scsitrap handoff main console scsi plan util font8x8
OBJS := $(addprefix build/,$(addsuffix .o,$(OBJNAMES)))

all: umacboot.bin tools
.PHONY: all tools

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
build/umacboot1m.elf: $(OBJS) umacboot.ld
	$(LD) -T umacboot.ld -Ttext 0x100000 -o $@ $(OBJS)

build/%.bin: build/%.elf
	$(OBJCOPY) -O binary $< $@

tools: umacdisk mkreloc umacboot.bin

mkreloc: tools/mkreloc.c include/umacboot.h
	$(HOSTCC) $(HOSTCFLAGS) -o $@ tools/mkreloc.c

umacdisk: tools/umacdisk.c include/umacboot.h
	$(HOSTCC) $(HOSTCFLAGS) -o $@ tools/umacdisk.c

umacboot.bin: mkreloc build/umacboot0.bin build/umacboot1m.bin
	./mkreloc -e build/umacboot0.elf -a build/umacboot0.bin -b build/umacboot1m.bin -o $@

clean:
	rm -f build/*