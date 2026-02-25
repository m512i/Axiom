#ifndef _AXIOM_REGISTERS_H
#define _AXIOM_REGISTERS_H

#include <types.h>

#define CR0_PE              (1ULL << 0)    /* Protected Mode Enable */
#define CR0_MP              (1ULL << 1)    /* Monitor Co-Processor */
#define CR0_EM              (1ULL << 2)    /* Emulation */
#define CR0_TS              (1ULL << 3)    /* Task Switched */
#define CR0_ET              (1ULL << 4)    /* Extension Type */
#define CR0_NE              (1ULL << 5)    /* Numeric Error */
#define CR0_WP              (1ULL << 16)   /* Write Protect */
#define CR0_AM              (1ULL << 18)   /* Alignment Mask */
#define CR0_NW              (1ULL << 29)   /* Not Write-through */
#define CR0_CD              (1ULL << 30)   /* Cache Disable */
#define CR0_PG              (1ULL << 31)   /* Paging */

/* CR4 bits */
#define CR4_VME             (1ULL << 0)    /* Virtual-8086 Mode Extensions */
#define CR4_PVI             (1ULL << 1)    /* Protected-Mode Virtual Interrupts */
#define CR4_TSD             (1ULL << 2)    /* Time Stamp Disable */
#define CR4_DE              (1ULL << 3)    /* Debugging Extensions */
#define CR4_PSE             (1ULL << 4)    /* Page Size Extension */
#define CR4_PAE             (1ULL << 5)    /* Physical Address Extension */
#define CR4_MCE             (1ULL << 6)    /* Machine Check Exception */
#define CR4_PGE             (1ULL << 7)    /* Page Global Enable */
#define CR4_PCE             (1ULL << 8)    /* Performance Counter Enable */
#define CR4_OSFXSR          (1ULL << 9)    /* OS FXSAVE/FXRSTOR Support */
#define CR4_OSXMMEXCPT      (1ULL << 10)   /* OS Unmasked SIMD FP Exceptions */
#define CR4_UMIP            (1ULL << 11)   /* User-Mode Instruction Prevention */
#define CR4_FSGSBASE        (1ULL << 16)   /* FSGSBASE Enable */
#define CR4_PCIDE           (1ULL << 17)   /* PCID Enable */
#define CR4_OSXSAVE         (1ULL << 18)   /* XSAVE and Processor Extended States */
#define CR4_SMEP            (1ULL << 20)   /* Supervisor Mode Execution Prevention */
#define CR4_SMAP            (1ULL << 21)   /* Supervisor Mode Access Prevention */

/* MSR 0xC0000080 */
#define EFER_SCE            (1ULL << 0)    /* SYSCALL Enable */
#define EFER_LME            (1ULL << 8)    /* Long Mode Enable */
#define EFER_LMA            (1ULL << 10)   /* Long Mode Active */
#define EFER_NXE            (1ULL << 11)   /* No-Execute Enable */
#define EFER_SVME           (1ULL << 12)   /* Secure Virtual Machine Enable */
#define EFER_LMSLE          (1ULL << 13)   /* Long Mode Segment Limit Enable */
#define EFER_FFXSR          (1ULL << 14)   /* Fast FXSAVE/FXRSTOR */
#define EFER_TCE            (1ULL << 15)   /* Translation Cache Extension */

#define RFLAGS_CF           (1ULL << 0)    /* Carry Flag */
#define RFLAGS_PF           (1ULL << 2)    /* Parity Flag */
#define RFLAGS_AF           (1ULL << 4)    /* Auxiliary Carry Flag */
#define RFLAGS_ZF           (1ULL << 6)    /* Zero Flag */
#define RFLAGS_SF           (1ULL << 7)    /* Sign Flag */
#define RFLAGS_TF           (1ULL << 8)    /* Trap Flag */
#define RFLAGS_IF           (1ULL << 9)    /* Interrupt Enable Flag */
#define RFLAGS_DF           (1ULL << 10)   /* Direction Flag */
#define RFLAGS_OF           (1ULL << 11)   /* Overflow Flag */
#define RFLAGS_IOPL_MASK    (3ULL << 12)   /* I/O Privilege Level */
#define RFLAGS_NT           (1ULL << 14)   /* Nested Task */
#define RFLAGS_RF           (1ULL << 16)   /* Resume Flag */
#define RFLAGS_VM           (1ULL << 17)   /* Virtual-8086 Mode */
#define RFLAGS_AC           (1ULL << 18)   /* Alignment Check */
#define RFLAGS_VIF          (1ULL << 19)   /* Virtual Interrupt Flag */
#define RFLAGS_VIP          (1ULL << 20)   /* Virtual Interrupt Pending */
#define RFLAGS_ID           (1ULL << 21)   /* ID Flag */

static inline uint64_t read_cr0(void)
{
    uint64_t val;
    __asm__ volatile ("mov %%cr0, %0" : "=r"(val));
    return val;
}

static inline void write_cr0(uint64_t val)
{
    __asm__ volatile ("mov %0, %%cr0" : : "r"(val) : "memory");
}

static inline uint64_t read_cr2(void)
{
    uint64_t val;
    __asm__ volatile ("mov %%cr2, %0" : "=r"(val));
    return val;
}

static inline uint64_t read_cr3(void)
{
    uint64_t val;
    __asm__ volatile ("mov %%cr3, %0" : "=r"(val));
    return val;
}

static inline void write_cr3(uint64_t val)
{
    __asm__ volatile ("mov %0, %%cr3" : : "r"(val) : "memory");
}

static inline uint64_t read_cr4(void)
{
    uint64_t val;
    __asm__ volatile ("mov %%cr4, %0" : "=r"(val));
    return val;
}

static inline void write_cr4(uint64_t val)
{
    __asm__ volatile ("mov %0, %%cr4" : : "r"(val) : "memory");
}

static inline uint64_t read_rflags(void)
{
    uint64_t val;
    __asm__ volatile ("pushfq; pop %0" : "=r"(val));
    return val;
}

#endif
