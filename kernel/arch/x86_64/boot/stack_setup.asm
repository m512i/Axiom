[BITS 64]

KERNEL_STACK_SIZE equ 16384

section .bss
align 16

global stack_bottom
global stack_top

stack_bottom:
    resb KERNEL_STACK_SIZE

stack_top:
