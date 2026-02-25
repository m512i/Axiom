[BITS 64]

section .text

global spinlock_acquire
global spinlock_release
global spinlock_try

spinlock_acquire:
.retry:

    mov eax, 0
    mov edx, 1
    lock cmpxchg [rdi], edx
    je .acquired

.spin:
    pause
    mov eax, [rdi]
    test eax, eax
    jnz .spin

    jmp .retry

.acquired:
    ret

spinlock_release:
    mov dword [rdi], 0
    ret

spinlock_try:
    mov eax, 0
    mov edx, 1
    lock cmpxchg [rdi], edx
    sete al
    movzx eax, al
    ret
