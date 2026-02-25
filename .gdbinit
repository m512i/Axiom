target remote localhost:1234
symbol-file build/bin/kernel.elf

set architecture i386:x86-64
set pagination off
set print pretty on

break kernel_main
break exception_handler

define hook-stop
    info registers rax rbx rcx rdx rsi rdi rbp rsp
    info registers rip rflags cs ss
    x/5i $rip
end

define show_pml4
    set $pml4 = (uint64_t *)$arg0
    set $i = 0
    while $i < 512
        if $pml4[$i] & 1
            printf "PML4[%d] = 0x%016lx\n", $i, $pml4[$i]
        end
        set $i = $i + 1
    end
end

define show_gdt
    set $gdtr_base = $arg0
    set $gdtr_limit = $arg1
    set $entries = ($gdtr_limit + 1) / 8
    set $i = 0
    while $i < $entries
        set $entry = *(uint64_t *)($gdtr_base + $i * 8)
        printf "GDT[%d] (sel=0x%02x) = 0x%016lx\n", $i, $i * 8, $entry
        set $i = $i + 1
    end
end

printf "Axiom GDB initialized. Waiting for kernel...\n"
