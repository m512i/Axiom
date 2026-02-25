#include <msr.h>
#include <types.h>

#define MSR_EFER            0xC0000080
#define MSR_STAR            0xC0000081
#define MSR_LSTAR           0xC0000082
#define MSR_CSTAR           0xC0000083
#define MSR_SFMASK          0xC0000084
#define MSR_FS_BASE         0xC0000100
#define MSR_GS_BASE         0xC0000101
#define MSR_KERNEL_GS_BASE  0xC0000102
#define MSR_APIC_BASE       0x0000001B
#define MSR_TSC             0x00000010
#define MSR_MTRR_DEF_TYPE   0x000002FF
#define MSR_PAT             0x00000277

#define EFER_SCE            (1ULL << 0)
#define EFER_LME            (1ULL << 8)
#define EFER_LMA            (1ULL << 10)
#define EFER_NXE            (1ULL << 11)

uint64_t msr_read(uint32_t msr)
{
    uint32_t low, high;
    __asm__ volatile (
        "rdmsr"
        : "=a"(low), "=d"(high)
        : "c"(msr)
    );
    return ((uint64_t)high << 32) | low;
}

void msr_write(uint32_t msr, uint64_t value)
{
    uint32_t low  = (uint32_t)(value & 0xFFFFFFFF);
    uint32_t high = (uint32_t)(value >> 32);
    __asm__ volatile (
        "wrmsr"
        :
        : "c"(msr), "a"(low), "d"(high)
    );
}

void msr_enable_nx(void)
{
    uint64_t efer = msr_read(MSR_EFER);
    efer |= EFER_NXE;
    msr_write(MSR_EFER, efer);
}

void msr_enable_syscall(void)
{
    uint64_t efer = msr_read(MSR_EFER);
    efer |= EFER_SCE;
    msr_write(MSR_EFER, efer);
}

void msr_set_syscall_target(uint64_t handler, uint16_t kernel_cs, uint16_t user_cs)
{

    uint64_t star = ((uint64_t)user_cs << 48) | ((uint64_t)kernel_cs << 32);
    msr_write(MSR_STAR, star);

    msr_write(MSR_LSTAR, handler);

    msr_write(MSR_SFMASK, 0x200);
}

uint64_t msr_get_apic_base(void)
{
    return msr_read(MSR_APIC_BASE) & 0xFFFFFFFFFFFFF000ULL;
}

void msr_set_gs_base(uint64_t base)
{
    msr_write(MSR_GS_BASE, base);
}

void msr_set_kernel_gs_base(uint64_t base)
{
    msr_write(MSR_KERNEL_GS_BASE, base);
}

uint64_t msr_read_tsc(void)
{
    uint32_t low, high;
    __asm__ volatile ("rdtsc" : "=a"(low), "=d"(high));
    return ((uint64_t)high << 32) | low;
}
