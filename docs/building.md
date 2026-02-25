# Axiom OS - Build Instructions

## Prerequisites

### Cross-Compiler Toolchain
You need an x86_64 ELF cross-compiler. Do **not** use your system's native GCC.

```bash
# Install dependencies (Ubuntu/Debian)
sudo apt install build-essential bison flex libgmp3-dev libmpc-dev \
    libmpfr-dev texinfo nasm xorriso grub-pc-bin grub-common qemu-system-x86

# Or use a pre-built cross-compiler
# See: https://wiki.osdev.org/GCC_Cross-Compiler
```

### Required Tools
- `x86_64-elf-gcc` - Cross-compiler
- `x86_64-elf-ld` - Cross-linker
- `nasm` - Netwide Assembler
- `grub-mkrescue` - GRUB ISO builder
- `xorriso` - ISO manipulation
- `qemu-system-x86_64` - Emulator

## Building

```bash
# Build the kernel
make

# Build and create bootable ISO
make iso

# Clean build artifacts
make clean
```

## Running

```bash
# Run in QEMU (direct kernel boot)
make run

# Run in QEMU with debug support (GDB on port 1234)
make debug

# Or use the helper scripts
./tools/run_qemu.sh
./tools/run_qemu.sh --debug
./tools/run_qemu.sh --memory 512M --cpus 4
```

## Debugging

```bash
# Terminal 1: Start QEMU in debug mode
make debug

# Terminal 2: Connect GDB
gdb -x .gdbinit

# GDB commands (defined in .gdbinit):
#   regs     - Print all registers
#   pagetbl  - Show page table info
#   stack    - Print stack trace
```

## Build Targets

| Target | Description |
|--------|-------------|
| `make` | Build kernel binary |
| `make iso` | Create bootable ISO |
| `make run` | Run in QEMU |
| `make debug` | Run in QEMU with GDB |
| `make clean` | Remove build artifacts |

## Configuration

Edit the `Makefile` to change:
- `CC` / `LD` / `AS` - Toolchain paths
- `CFLAGS` - Compiler flags
- `QEMU_FLAGS` - QEMU options
