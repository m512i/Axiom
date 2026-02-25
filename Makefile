CROSS   := D:/x86_64/bin/x86_64-elf
CC      := $(CROSS)-gcc
LD      := $(CROSS)-ld
AS      := nasm
OBJCOPY := $(CROSS)-objcopy

BUILD   := build
OBJ     := $(BUILD)/obj
BIN     := $(BUILD)/bin
ISO     := $(BUILD)/iso

INCLUDES := -Iinclude            \
            -Iinclude/arch/x86_64 \
            -Iinclude/kernel      \
            -Iinclude/lib         \
            -Iinclude/drivers     \
            -Iinclude/fs

CFLAGS  := -ffreestanding -nostdlib -fno-builtin -fno-stack-protector \
           -mno-red-zone -mno-sse -mno-sse2 -mcmodel=large           \
           -fno-omit-frame-pointer                                    \
           -Wall -Wextra -O2 -g                                       \
           $(INCLUDES)

ASFLAGS := -f elf64 -g -F dwarf

LDFLAGS := -nostdlib -z max-page-size=0x1000

KERNEL_LD := linker/kernel.ld
BOOT_LD   := linker/boot.ld
USER_LD   := linker/user.ld

USER_CFLAGS  := -ffreestanding -nostdlib -fno-builtin -fno-stack-protector \
                -mno-red-zone -mno-sse -mno-sse2 -Wall -Wextra -O2 -g     \
                -Iuser/libc/include
USER_LDFLAGS := -nostdlib -z max-page-size=0x1000

KERNEL_C   := $(shell find kernel -name '*.c'   2>/dev/null)
KERNEL_ASM := $(shell find kernel -name '*.asm' 2>/dev/null)

BOOT_STAGE1 := bootloader/bios/stage1.asm
BOOT_STAGE2 := bootloader/bios/stage2.asm

KERNEL_C_OBJ   := $(patsubst %.c,  $(OBJ)/%.o,     $(KERNEL_C))
KERNEL_ASM_OBJ := $(patsubst %.asm,$(OBJ)/%.asm.o, $(KERNEL_ASM))

USER_CRT0      := $(OBJ)/user/libc/crt0.asm.o
USER_LIBC_SRC  := user/libc/string.c user/libc/stdio.c user/libc/stdlib.c user/libc/unistd.c
USER_LIBC_OBJ  := $(patsubst user/libc/%.c,$(OBJ)/user/libc/%.o,$(USER_LIBC_SRC))

USER_PROG_NAMES := init shell ls cat echo mkdir rmdir rm clear touch uname wc stat sync
USER_PROGRAMS   := $(patsubst %,$(BIN)/user/%.elf,$(USER_PROG_NAMES))
USER_EMBED_OBJ  := $(patsubst %,$(OBJ)/user/%.elf.o,$(USER_PROG_NAMES))

ALL_KERNEL_OBJ := $(KERNEL_ASM_OBJ) $(KERNEL_C_OBJ) $(USER_EMBED_OBJ)

.PHONY: all kernel bootloader user iso run debug clean

all: kernel bootloader

kernel: $(BIN)/axiom.elf

bootloader: $(BIN)/stage1.bin $(BIN)/stage2.bin

$(BIN)/axiom.elf: $(ALL_KERNEL_OBJ) $(KERNEL_LD)
	@mkdir -p $(dir $@)
	$(LD) $(LDFLAGS) -T $(KERNEL_LD) -o $@ $(ALL_KERNEL_OBJ)
	@echo "  LINK  $@"

$(BIN)/stage1.bin: $(BOOT_STAGE1)
	@mkdir -p $(dir $@)
	$(AS) -f bin $< -o $@
	@echo "  BIN   $<"

$(BIN)/stage2.bin: $(BOOT_STAGE2) bootloader/bios/a20_enable.asm \
                   bootloader/bios/gdt_setup.asm \
                   bootloader/bios/long_mode_transition.asm
	@mkdir -p $(dir $@)
	$(AS) -f bin $< -o $@
	@echo "  BIN   $<"

$(OBJ)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@
	@echo "  CC    $<"

$(OBJ)/%.asm.o: %.asm
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) $< -o $@
	@echo "  AS    $<"

$(USER_CRT0): user/libc/crt0.asm
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) $< -o $@
	@echo "  AS    $< (user crt0)"

$(OBJ)/user/libc/%.o: user/libc/%.c
	@mkdir -p $(dir $@)
	$(CC) $(USER_CFLAGS) -c $< -o $@
	@echo "  CC    $< (libc)"

$(BIN)/user/%.elf: user/bin/%.c $(USER_CRT0) $(USER_LIBC_OBJ) $(USER_LD)
	@mkdir -p $(dir $@)
	@mkdir -p $(OBJ)/user/bin
	$(CC) $(USER_CFLAGS) -c $< -o $(OBJ)/user/bin/$*.o
	$(LD) $(USER_LDFLAGS) -T $(USER_LD) -o $@ $(USER_CRT0) $(OBJ)/user/bin/$*.o $(USER_LIBC_OBJ)
	@echo "  LINK  $@ (user)"

$(OBJ)/user/%.elf.o: $(BIN)/user/%.elf
	@mkdir -p $(dir $@)
	$(OBJCOPY) -I binary -O elf64-x86-64 -B i386:x86-64 \
	    --rename-section .data=.rodata,alloc,load,readonly,data,contents \
	    $< $@
	@echo "  EMBED $<"

iso:
	@mkdir -p $(ISO)/boot/grub
	cp $(BIN)/axiom.elf $(ISO)/boot/axiom.elf
	cp config/grub.cfg  $(ISO)/boot/grub/grub.cfg
	grub-mkrescue -o $(BIN)/axiom.iso $(ISO)
	@echo "  ISO   $(BIN)/axiom.iso"

$(BIN)/disk.img:
	@mkdir -p $(dir $@)
	qemu-img create -f raw $@ 64M
	@echo "  DISK  $@"

run: $(BIN)/disk.img
	qemu-system-x86_64           \
	    -cdrom $(BIN)/axiom.iso   \
	    -boot d                   \
	    -m 256M -smp 2            \
	    -serial stdio             \
	    -drive file=$(BIN)/disk.img,if=none,id=nvme0,format=raw \
	    -device nvme,serial=axiom-nvme0,drive=nvme0 \
	    -no-reboot -no-shutdown

run-nographic: $(BIN)/disk.img
	qemu-system-x86_64           \
	    -cdrom $(BIN)/axiom.iso   \
	    -boot d                   \
	    -m 256M -smp 2            \
	    -serial mon:stdio          \
	    -nographic                \
	    -drive file=$(BIN)/disk.img,if=none,id=nvme0,format=raw \
	    -device nvme,serial=axiom-nvme0,drive=nvme0 \
	    -no-reboot -no-shutdown

debug:
	qemu-system-x86_64           \
	    -cdrom $(BIN)/axiom.iso   \
	    -m 256M -smp 2            \
	    -serial mon:stdio          \
	    -nographic                \
	    -no-reboot -no-shutdown   \
	    -s -S &
	@echo "Waiting for GDB on :1234 …"
	gdb -x .gdbinit

clean:
	rm -rf $(BUILD)
