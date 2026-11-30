AS      := nasm
CC      := gcc
LD      := ld
OBJCOPY := objcopy

CFLAGS  := -m32 -ffreestanding -fno-pie -fno-stack-protector -nostdlib -Wall -Wextra -Iinclude
LDFLAGS := -m elf_i386 -T linker.ld

BUILD_DIR := build
BOOT_BIN  := $(BUILD_DIR)/boot.bin
ENTRY_OBJ := $(BUILD_DIR)/entry.o
KERNEL_C  := $(wildcard kernel/*.c)
KERNEL_O  := $(patsubst kernel/%.c,$(BUILD_DIR)/%.o,$(KERNEL_C))
KERNEL_ELF:= $(BUILD_DIR)/kernel.elf
KERNEL_BIN:= $(BUILD_DIR)/kernel.bin
IMG_FILE  := $(BUILD_DIR)/chickenos.img

.PHONY: all clean qemu

all: $(IMG_FILE)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BOOT_BIN): boot/boot.asm | $(BUILD_DIR)
	$(AS) -f bin $< -o $@

$(ENTRY_OBJ): boot/entry.asm | $(BUILD_DIR)
	$(AS) -f elf32 $< -o $@

$(BUILD_DIR)/%.o: kernel/%.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

$(KERNEL_ELF): $(ENTRY_OBJ) $(KERNEL_O) linker.ld | $(BUILD_DIR)
	$(LD) $(LDFLAGS) $(ENTRY_OBJ) $(KERNEL_O) -o $@

$(KERNEL_BIN): $(KERNEL_ELF)
	$(OBJCOPY) -O binary $< $@

$(IMG_FILE): $(BOOT_BIN) $(KERNEL_BIN) scripts/build_img.sh
	bash scripts/build_img.sh

qemu: $(IMG_FILE)
	bash scripts/run_qemu.sh

clean:
	rm -rf $(BUILD_DIR)
