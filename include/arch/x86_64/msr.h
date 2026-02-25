#ifndef _AXIOM_MSR_H
#define _AXIOM_MSR_H

#include <types.h>

#define MSR_APIC_BASE       0x0000001B
#define MSR_EFER            0xC0000080
#define MSR_STAR            0xC0000081
#define MSR_LSTAR           0xC0000082
#define MSR_CSTAR           0xC0000083
#define MSR_SFMASK          0xC0000084
#define MSR_FS_BASE         0xC0000100
#define MSR_GS_BASE         0xC0000101
#define MSR_KERNEL_GS_BASE  0xC0000102
#define MSR_TSC_AUX         0xC0000103
#define MSR_PAT             0x00000277
#define MSR_MTRR_DEF_TYPE   0x000002FF

#define EFER_SCE            (1ULL << 0)   /* SYSCALL Enable */
#define EFER_LME            (1ULL << 8)   /* Long Mode Enable */
#define EFER_LMA            (1ULL << 10)  /* Long Mode Active */
#define EFER_NXE            (1ULL << 11)  /* No-Execute Enable */

uint64_t msr_read(uint32_t msr);
void     msr_write(uint32_t msr, uint64_t value);
void     msr_set_bits(uint32_t msr, uint64_t bits);
void     msr_clear_bits(uint32_t msr, uint64_t bits);
void     msr_enable_nx(void);
void     msr_enable_syscall(void);
void     msr_set_syscall_target(uint64_t handler, uint16_t kernel_cs, uint16_t user_cs);
uint64_t msr_get_apic_base(void);
void     msr_set_gs_base(uint64_t base);

#endif /* _AXIOM_MSR_H */
