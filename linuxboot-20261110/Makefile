# Reproducible ARC freestanding kernel build. Box-only; no firmware, no
# physical actuation, no GitHub writes.
SOURCE_DATE_EPOCH ?= 1762761600
export SOURCE_DATE_EPOCH
LC_ALL := C
export LC_ALL
TZ := UTC
export TZ

CC := gcc
AS := gcc
LD := ld
OBJCOPY := objcopy
PYTHON := python3

CFLAGS := -std=gnu11 -ffreestanding -fno-stack-protector -fno-pic -fno-pie \
	-mno-red-zone -m64 -mgeneral-regs-only -fno-asynchronous-unwind-tables \
	-nostdlib -Wall -Wextra -Werror -O2 -Iinclude \
	-ffile-prefix-map=$(CURDIR)=. -fdebug-prefix-map=$(CURDIR)=. \
	-fmacro-prefix-map=$(CURDIR)=. -fno-ident \
	-DSOURCE_DATE_EPOCH=$(SOURCE_DATE_EPOCH)
ASFLAGS := $(CFLAGS)
LDFLAGS := -nostdld -nostdlib -static --nmagic --build-id=none -z max-page-size=0x1000
# GNU ld uses -nostdlib; -nostdld is wrong — corrected below.

BUILD := build
KERNEL_OBJS := \
	$(BUILD)/head.o \
	$(BUILD)/state.o \
	$(BUILD)/serial.o \
	$(BUILD)/boot_params.o \
	$(BUILD)/mm.o \
	$(BUILD)/gdt.o \
	$(BUILD)/idt.o \
	$(BUILD)/isr.o \
	$(BUILD)/timer.o \
	$(BUILD)/sched.o \
	$(BUILD)/workers.o \
	$(BUILD)/kmain.o

LOADER_OBJS := \
	$(BUILD)/loader_head.o \
	$(BUILD)/loader_main.o

.PHONY: all clean test repro checkpatch meta
all: $(BUILD)/arc-bzImage $(BUILD)/lretq-loader-bzImage

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/head.o: boot/head.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/isr.o: kernel/isr.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/workers.o: kernel/workers.S | $(BUILD)
	$(CC) $(ASFLAGS) -c $< -o $@

$(BUILD)/loader_head.o: boot/loader_head.S | $(BUILD)
	$(CC) -m32 -ffreestanding -fno-pic -fno-pie -fno-ident \
		-ffile-prefix-map=$(CURDIR)=. -fdebug-prefix-map=$(CURDIR)=. \
		-Wall -Wextra -Werror -c $< -o $@

$(BUILD)/setup16.o: boot/setup16.S | $(BUILD)
	$(CC) -m32 -c $< -o $@

$(BUILD)/setup16.bin: $(BUILD)/setup16.o
	$(OBJCOPY) -O binary -j .text $< $@

$(BUILD)/%.o: kernel/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD)/loader_main.o: boot/loader_main.c | $(BUILD)
	$(CC) -m32 -std=gnu11 -ffreestanding -fno-stack-protector -fno-pic -fno-pie \
		-fno-ident -ffile-prefix-map=$(CURDIR)=. -fdebug-prefix-map=$(CURDIR)=. \
		-Wall -Wextra -Werror -Wno-int-to-pointer-cast -Wno-pointer-to-int-cast \
		-O2 -Iinclude -c $< -o $@

$(BUILD)/arc-kernel.elf: $(KERNEL_OBJS) linker/kernel.ld
	ld -nostdlib -static --nmagic --build-id=none -z max-page-size=0x1000 \
		-T linker/kernel.ld -o $@ $(KERNEL_OBJS)

$(BUILD)/arc-kernel.bin: $(BUILD)/arc-kernel.elf
	$(OBJCOPY) -O binary $< $@

$(BUILD)/arc-bzImage: $(BUILD)/arc-kernel.bin $(BUILD)/setup16.bin scripts/mkbzimage.py
	$(PYTHON) scripts/mkbzimage.py --code32-start 0x1000000 \
		--pref-address 0x1000000 --setup16 $(BUILD)/setup16.bin $< $@

$(BUILD)/lretq-loader.elf: $(LOADER_OBJS) linker/loader.ld
	ld -m elf_i386 -nostdlib -static --build-id=none -z max-page-size=0x1000 \
		-T linker/loader.ld -o $@ $(LOADER_OBJS)

$(BUILD)/lretq-loader.bin: $(BUILD)/lretq-loader.elf
	$(OBJCOPY) -O binary $< $@

$(BUILD)/lretq-loader-bzImage: $(BUILD)/lretq-loader.bin $(BUILD)/setup16.bin scripts/mkbzimage.py
	$(PYTHON) scripts/mkbzimage.py --code32-start 0x100000 \
		--pref-address 0x100000 --setup16 $(BUILD)/setup16.bin $< $@

clean:
	rm -rf $(BUILD)

checkpatch:
	bash scripts/checkpatch.sh

repro: all
	sha256sum $(BUILD)/arc-bzImage $(BUILD)/lretq-loader-bzImage \
		$(BUILD)/arc-kernel.bin $(BUILD)/lretq-loader.bin > $(BUILD)/SHA256SUMS
	rm -rf $(BUILD)/repro
	mkdir -p $(BUILD)/repro
	$(MAKE) BUILD=$(BUILD)/repro all
	sha256sum $(BUILD)/repro/arc-bzImage $(BUILD)/repro/lretq-loader-bzImage \
		> $(BUILD)/SHA256SUMS.repro
	cmp $(BUILD)/arc-bzImage $(BUILD)/repro/arc-bzImage
	cmp $(BUILD)/lretq-loader-bzImage $(BUILD)/repro/lretq-loader-bzImage
	echo "REPRO_OK"

meta: all
	$(PYTHON) scripts/write_meta.py

test: all meta
	-bash scripts/repro_two_dirs.sh
	$(PYTHON) scripts/run_tests.py
