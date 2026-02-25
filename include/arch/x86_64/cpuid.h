#ifndef _AXIOM_CPUID_H
#define _AXIOM_CPUID_H

#include <types.h>

#define CPUID_VENDOR            0x00000000
#define CPUID_FEATURES          0x00000001
#define CPUID_CACHE_TLB         0x00000002
#define CPUID_SERIAL            0x00000003
#define CPUID_TOPOLOGY          0x0000000B
#define CPUID_EXT_FEATURES      0x00000007

#define CPUID_EXT_MAX           0x80000000
#define CPUID_EXT_FEATURES_1    0x80000001
#define CPUID_EXT_BRAND_1       0x80000002
#define CPUID_EXT_BRAND_2       0x80000003
#define CPUID_EXT_BRAND_3       0x80000004
#define CPUID_EXT_ADDR_SIZE     0x80000008

#define CPUID_FEAT_EDX_FPU      (1 << 0)
#define CPUID_FEAT_EDX_TSC      (1 << 4)
#define CPUID_FEAT_EDX_MSR      (1 << 5)
#define CPUID_FEAT_EDX_PAE      (1 << 6)
#define CPUID_FEAT_EDX_APIC     (1 << 9)
#define CPUID_FEAT_EDX_SSE      (1 << 25)
#define CPUID_FEAT_EDX_SSE2     (1 << 26)

#define CPUID_FEAT_ECX_SSE3     (1 << 0)
#define CPUID_FEAT_ECX_SSE41    (1 << 19)
#define CPUID_FEAT_ECX_SSE42    (1 << 20)
#define CPUID_FEAT_ECX_X2APIC   (1 << 21)
#define CPUID_FEAT_ECX_AVX      (1 << 28)

#define CPUID_EXT_EDX_NX        (1 << 20)
#define CPUID_EXT_EDX_1GB       (1 << 26)
#define CPUID_EXT_EDX_LM        (1 << 29)

void        cpuid_init(void);
void        cpuid_print_info(void);

int         cpuid_has_apic(void);
int         cpuid_has_msr(void);
int         cpuid_has_sse(void);
int         cpuid_has_sse2(void);
int         cpuid_has_sse3(void);
int         cpuid_has_avx(void);
int         cpuid_has_x2apic(void);
int         cpuid_has_tsc(void);
int         cpuid_has_pae(void);
int         cpuid_has_long_mode(void);
int         cpuid_has_nx(void);
int         cpuid_has_1gb_pages(void);

const char *cpuid_vendor(void);
const char *cpuid_brand(void);

#endif
