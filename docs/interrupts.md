# Axiom OS - Interrupt Vector Map

## CPU Exceptions (Vectors 0-31)

| Vector | Name | Type | Error Code |
|--------|------|------|------------|
| 0 | Division Error | Fault | No |
| 1 | Debug | Fault/Trap | No |
| 2 | NMI | Interrupt | No |
| 3 | Breakpoint | Trap | No |
| 4 | Overflow | Trap | No |
| 5 | Bound Range Exceeded | Fault | No |
| 6 | Invalid Opcode | Fault | No |
| 7 | Device Not Available | Fault | No |
| 8 | Double Fault | Abort | Yes (0) |
| 9 | Coprocessor Segment Overrun | Fault | No |
| 10 | Invalid TSS | Fault | Yes |
| 11 | Segment Not Present | Fault | Yes |
| 12 | Stack-Segment Fault | Fault | Yes |
| 13 | General Protection Fault | Fault | Yes |
| 14 | Page Fault | Fault | Yes |
| 15 | Reserved | - | - |
| 16 | x87 FPU Error | Fault | No |
| 17 | Alignment Check | Fault | Yes (0) |
| 18 | Machine Check | Abort | No |
| 19 | SIMD Exception | Fault | No |
| 20 | Virtualization Exception | Fault | No |
| 21 | Control Protection | Fault | Yes |
| 22-31 | Reserved | - | - |

## Hardware IRQs (Vectors 32-47)

| Vector | IRQ | Device |
|--------|-----|--------|
| 32 | 0 | LAPIC Timer |
| 33 | 1 | Keyboard |
| 34 | 2 | Cascade (PIC2) |
| 35 | 3 | COM2 |
| 36 | 4 | COM1 |
| 37 | 5 | LPT2 |
| 38 | 6 | Floppy |
| 39 | 7 | LPT1 / Spurious |
| 40 | 8 | RTC |
| 41 | 9 | Available |
| 42 | 10 | Available |
| 43 | 11 | Available |
| 44 | 12 | PS/2 Mouse |
| 45 | 13 | FPU |
| 46 | 14 | Primary ATA |
| 47 | 15 | Secondary ATA |

## System Vectors (48+)

| Vector | Purpose |
|--------|---------|
| 48-63 | MSI/MSI-X device interrupts |
| 64-127 | Available for IO APIC routing |
| 128 | Syscall (future) |
| 255 | LAPIC Spurious Interrupt |

## Page Fault Error Code (CR2 = faulting address)

| Bit | Meaning |
|-----|---------|
| 0 | P - Page present (0 = not present, 1 = protection violation) |
| 1 | W - Write access (0 = read, 1 = write) |
| 2 | U - User mode (0 = supervisor, 1 = user) |
| 3 | RSVD - Reserved bit set in page table |
| 4 | I/D - Instruction fetch |
