# Axiom OS - Memory Map

## Physical Memory Layout

| Address Range | Size | Description |
|---|---|---|
| `0x00000000 - 0x000003FF` | 1 KB | Real Mode IVT |
| `0x00000400 - 0x000004FF` | 256 B | BIOS Data Area |
| `0x00000500 - 0x00007BFF` | ~30 KB | Free (usable by bootloader) |
| `0x00007C00 - 0x00007DFF` | 512 B | Stage 1 (MBR) |
| `0x00007E00 - 0x00007FFF` | 512 B | Stage 2 start |
| `0x00008000 - 0x0000FFFF` | 32 KB | AP Trampoline / Stage 2 |
| `0x00010000 - 0x0009FFFF` | 576 KB | Free (conventional memory) |
| `0x000A0000 - 0x000BFFFF` | 128 KB | VGA framebuffer |
| `0x000C0000 - 0x000FFFFF` | 256 KB | BIOS ROM / Option ROMs |
| `0x00100000 - ...` | Variable | Kernel loaded here (1 MB+) |
| `...` | Variable | Free memory (managed by PMM) |
| `0xFEC00000` | 4 KB | IO APIC MMIO |
| `0xFEE00000` | 4 KB | Local APIC MMIO |

## Virtual Memory Layout (Higher Half)

| Virtual Address | Maps To | Description |
|---|---|---|
| `0xFFFFFFFF80000000` | Physical 0x00000000 | Kernel base (identity offset) |
| `0xFFFFFFFF80100000` | Physical 0x00100000 | Kernel .text start |
| `0xFFFFFFFF800B8000` | Physical 0x000B8000 | VGA text buffer |
| `0xFFFFFFFF80000000 + phys` | Physical address | Direct mapping |

## Page Table Structure

```
PML4 (Level 4) → 512 entries × 512 GB = 256 TB
  PDPT (Level 3) → 512 entries × 1 GB = 512 GB
    PD (Level 2) → 512 entries × 2 MB = 1 GB
      PT (Level 1) → 512 entries × 4 KB = 2 MB
```

- **Recursive mapping**: PML4 entry 510 points to PML4 itself
- **Kernel mapping**: PML4 entry 511 (0xFFFFFFFF80000000+)
- **User space**: PML4 entries 0-255 (0x0000000000000000+)

## Kernel Stack

- **Size**: 16 KB (4 pages)
- **Location**: BSS section (defined in `stack_setup.asm`)
- **Guard page**: Unmapped page below stack for overflow detection

## AP (Application Processor) Stacks

- **Size**: 8 KB per AP
- **Allocation**: Dynamically allocated by PMM during SMP init
